#include "SelectionAnalysis.h"

#include <algorithm>
#include <functional>

#include "RawTokens.h"
#include "RefusalCodes.h"
#include "SourceText.h"
#include "Support.h"
#include "Verification.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/Attr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/QualTypeNames.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"
#include "clang/Basic/Builtins.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Lex/Lexer.h"

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

struct OffsetRange {
    unsigned begin = 0;
    unsigned end = 0;
};

std::optional<OffsetRange> offsetRangeOf(const SourceManager &sourceManager, const LangOptions &options,
                                         SourceRange range, const std::string &file) {
    if (range.getBegin().isMacroID() || range.getEnd().isMacroID()) {
        return std::nullopt;
    }
    auto begin = fileOffsetOf(sourceManager, range.getBegin());
    auto end = fileOffsetOf(sourceManager, Lexer::getLocForEndOfToken(range.getEnd(), 0, sourceManager, options));
    if (!begin || !end || begin->file != file || end->file != file) {
        return std::nullopt;
    }
    return OffsetRange{.begin = begin->offset, .end = end->offset};
}

// A statement's range, including the `;` that ends an expression statement.
std::optional<OffsetRange> statementRangeOf(const SourceManager &sourceManager, const LangOptions &options,
                                            const Stmt *statement, const std::string &file) {
    auto range = offsetRangeOf(sourceManager, options, statement->getSourceRange(), file);
    if (!range) {
        return std::nullopt;
    }
    auto afterSemicolon = Lexer::findLocationAfterToken(statement->getEndLoc(), tok::semi, sourceManager, options,
                                                        /*SkipTrailingWhitespaceAndNewLine=*/false);
    if (afterSemicolon.isValid() && !isa<DeclStmt>(statement)) {
        if (auto end = fileOffsetOf(sourceManager, afterSemicolon); end && end->file == file) {
            range->end = end->offset;
        }
    }
    return range;
}

bool isImplicitWrapper(const Expr *expression) {
    if (isa<ImplicitCastExpr, FullExpr, MaterializeTemporaryExpr, CXXBindTemporaryExpr, CXXDefaultArgExpr,
            OpaqueValueExpr>(expression)) {
        return true;
    }
    if (const auto *construction = dyn_cast<CXXConstructExpr>(expression)) {
        return !isa<CXXTemporaryObjectExpr>(construction) && construction->getParenOrBraceRange().isInvalid() &&
               !construction->isListInitialization();
    }
    return false;
}

class SelectionFinder : public RecursiveASTVisitor<SelectionFinder> {
  public:
    SelectionFinder(ASTContext &context, const std::string &file, unsigned start, unsigned end)
        : sourceManager_(context.getSourceManager()), options_(context.getLangOpts()), file_(file), start_(start),
          end_(end) {}

    bool VisitStmt(Stmt *statement) {
        if (const auto *expression = dyn_cast<Expr>(statement); expression && !expression_ && !block_) {
            if (!isImplicitWrapper(expression)) {
                auto range = offsetRangeOf(sourceManager_, options_, expression->getSourceRange(), file_);
                if (range && range->begin == start_ && range->end == end_) {
                    expression_ = expression;
                }
            }
        }
        if (const auto *block = dyn_cast<CompoundStmt>(statement); block && !block_) {
            findStatements(block);
        }
        return true;
    }

    const Expr *expression_ = nullptr;
    const CompoundStmt *block_ = nullptr;
    std::vector<const Stmt *> statements_;
    bool endsBlock_ = false;

  private:
    void findStatements(const CompoundStmt *block) {
        std::vector<const Stmt *> selected;
        bool started = false;
        const Stmt *last = block->body_empty() ? nullptr : block->body_back();
        for (const auto *child : block->body()) {
            auto range = statementRangeOf(sourceManager_, options_, child, file_);
            if (!range) {
                if (started) {
                    return;
                }
                continue;
            }
            if (range->begin == start_) {
                started = true;
            }
            if (started) {
                selected.push_back(child);
                if (range->end == end_) {
                    block_ = block;
                    statements_ = selected;
                    endsBlock_ = child == last;
                    return;
                }
                if (range->end > end_) {
                    return;
                }
            }
        }
    }

    const SourceManager &sourceManager_;
    const LangOptions &options_;
    const std::string &file_;
    unsigned start_;
    unsigned end_;
};

const Expr *ignoringParens(const Expr *expression) { return expression->IgnoreParens(); }

const Stmt *parentIgnoringParens(ASTContext &context, const Stmt *statement) {
    auto parents = context.getParents(*statement);
    while (parents.size() == 1) {
        const auto *parent = parents[0].get<Stmt>();
        if (!parent || !isa<ParenExpr>(parent)) {
            return parent;
        }
        parents = context.getParents(*parent);
    }
    return nullptr;
}

enum class VariableUse { Read, Write, Other };

VariableUse classifyUse(ASTContext &context, const DeclRefExpr *reference) {
    const auto *parent = parentIgnoringParens(context, reference);
    if (const auto *cast = dyn_cast_or_null<ImplicitCastExpr>(parent);
        cast && cast->getCastKind() == CK_LValueToRValue) {
        return VariableUse::Read;
    }
    // The result of an assignment or of a prefix increment refers to the variable, and could alias it.
    if (const auto *binary = dyn_cast_or_null<BinaryOperator>(parent);
        binary && binary->isAssignmentOp() && ignoringParens(binary->getLHS()) == reference) {
        return isWriteWhoseResultIsOnlyReadOrDiscarded(context, binary) ? VariableUse::Write : VariableUse::Other;
    }
    if (const auto *unary = dyn_cast_or_null<UnaryOperator>(parent); unary && unary->isIncrementDecrementOp()) {
        return isWriteWhoseResultIsOnlyReadOrDiscarded(context, unary) ? VariableUse::Write : VariableUse::Other;
    }
    return VariableUse::Other;
}

// Variables whose address is taken, that a reference binds to, or that a lambda captures by reference anywhere in
// the function: code in the selection could change them through the alias, so they are passed by reference.
class AliasFinder : public RecursiveASTVisitor<AliasFinder> {
  public:
    explicit AliasFinder(ASTContext &context) : context_(context) {}

    bool VisitDeclRefExpr(DeclRefExpr *reference) {
        if (const auto *variable = dyn_cast<VarDecl>(reference->getDecl())) {
            if (classifyUse(context_, reference) == VariableUse::Other) {
                aliased.insert(variable);
            }
        }
        return true;
    }

    bool VisitLambdaExpr(LambdaExpr *lambda) {
        for (const auto &capture : lambda->captures()) {
            if (capture.capturesVariable() && capture.getCaptureKind() == LCK_ByRef) {
                if (const auto *variable = dyn_cast<VarDecl>(capture.getCapturedVar())) {
                    aliased.insert(variable);
                }
            }
        }
        return true;
    }

    std::set<const VarDecl *> aliased;

  private:
    ASTContext &context_;
};

// Nothing of the full-expression runs after the expression but converting its value, so nothing else can observe a
// temporary it creates being destroyed early, as a call that kept its address could.
bool isWholeFullExpression(ASTContext &context, const Expr *expression) {
    DynTypedNode node = DynTypedNode::create(*expression);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return false;
        }
        const auto *parent = parents[0].get<Stmt>();
        if (isa_and_nonnull<ParenExpr, ImplicitCastExpr, ExprWithCleanups>(parent)) {
            node = parents[0];
            continue;
        }
        return !isa_and_nonnull<Expr>(parent);
    }
}

// A class object's constructor and member functions see `this`; a lambda's do not.
bool isTemporaryThatCanKeepItsAddress(const MaterializeTemporaryExpr *temporary) {
    const auto *record = temporary->getType()->getAsCXXRecordDecl();
    return record && !record->isLambda();
}

bool containsSourceLocationBuiltin(const Stmt *statement) {
    if (!statement) {
        return false;
    }
    if (isa<SourceLocExpr, PredefinedExpr>(statement)) {
        return true;
    }
    if (const auto *defaultArgument = dyn_cast<CXXDefaultArgExpr>(statement)) {
        return containsSourceLocationBuiltin(defaultArgument->getExpr());
    }
    if (const auto *defaultInitializer = dyn_cast<CXXDefaultInitExpr>(statement)) {
        return containsSourceLocationBuiltin(defaultInitializer->getExpr());
    }
    for (const auto *child : statement->children()) {
        if (containsSourceLocationBuiltin(child)) {
            return true;
        }
    }
    return false;
}

// Memory from alloca is freed, and a context saved by setjmp ends, when the function that called them returns.
bool dependsOnTheStackFrameItIsCalledIn(const CallExpr *call) {
    const auto *callee = call->getDirectCallee();
    if (!callee) {
        return false;
    }
    if (callee->hasAttr<ReturnsTwiceAttr>()) {
        return true;
    }
    static const std::set<std::string> names{
        "alloca",
        "_alloca",
        "__builtin_alloca",
        "__builtin_alloca_with_align",
        "__builtin_alloca_uninitialized",
        "__builtin_alloca_with_align_uninitialized",
        "__builtin_frame_address",
        "__builtin_return_address",
        "__builtin_va_start",
        "__builtin_va_end",
        "__builtin_va_copy",
        "setjmp",
        "_setjmp",
        "__sigsetjmp",
        "sigsetjmp",
        "__builtin_setjmp",
        "vfork",
        "getcontext",
    };
    return callee->getIdentifier() && names.contains(callee->getName().str());
}

// The variables and members that a glvalue expression can refer to as a whole: itself, the operands of a conditional
// expression, the right operand of a comma, the object of a member access and the array of a subscript.
void collectPotentialResults(const Expr *expression, std::vector<const Expr *> &results) {
    expression = expression->IgnoreParens();
    if (isa<DeclRefExpr>(expression)) {
        results.push_back(expression);
    } else if (const auto *member = dyn_cast<MemberExpr>(expression)) {
        results.push_back(expression);
        if (!member->isArrow()) {
            collectPotentialResults(member->getBase(), results);
        }
    } else if (const auto *conditional = dyn_cast<AbstractConditionalOperator>(expression)) {
        collectPotentialResults(conditional->getTrueExpr(), results);
        collectPotentialResults(conditional->getFalseExpr(), results);
    } else if (const auto *binary = dyn_cast<BinaryOperator>(expression)) {
        if (binary->getOpcode() == BO_Comma) {
            collectPotentialResults(binary->getRHS(), results);
        } else if (binary->getOpcode() == BO_PtrMemD) {
            collectPotentialResults(binary->getLHS(), results);
        }
    } else if (const auto *subscript = dyn_cast<ArraySubscriptExpr>(expression)) {
        collectPotentialResults(subscript->getBase(), results);
    } else if (const auto *cast = dyn_cast<ImplicitCastExpr>(expression)) {
        auto kind = cast->getCastKind();
        if (kind == CK_NoOp || kind == CK_ArrayToPointerDecay || kind == CK_DerivedToBase ||
            kind == CK_UncheckedDerivedToBase) {
            collectPotentialResults(cast->getSubExpr(), results);
        }
    }
}

// `return x;` and `throw x;` move from a local variable of class type; they would copy from a call that returns a
// reference to it.
bool isMovedFromByReturnOrThrow(ASTContext &context, const Expr *expression) {
    const auto *reference = dyn_cast<DeclRefExpr>(expression->IgnoreParens());
    const auto *variable = reference ? dyn_cast<VarDecl>(reference->getDecl()) : nullptr;
    if (!variable || !variable->hasLocalStorage() || !variable->getType().getNonReferenceType()->isRecordType()) {
        return false;
    }
    DynTypedNode node = DynTypedNode::create(*expression);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return false;
        }
        const auto *parent = parents[0].get<Stmt>();
        if (!parent) {
            return false;
        }
        if (isa<ReturnStmt, CoreturnStmt, CXXThrowExpr>(parent)) {
            return true;
        }
        const auto *construction = dyn_cast<CXXConstructExpr>(parent);
        bool isImplicitConstruction = construction && !isa<CXXTemporaryObjectExpr>(construction) &&
                                      construction->getNumArgs() == 1 &&
                                      construction->getParenOrBraceRange().isInvalid();
        if (!isImplicitConstruction &&
            !isa<ParenExpr, ImplicitCastExpr, ExprWithCleanups, MaterializeTemporaryExpr, CXXBindTemporaryExpr>(
                parent)) {
            return false;
        }
        node = parents[0];
    }
}

bool isDecltypeAuto(QualType type) {
    const auto *deduced = type.isNull() ? nullptr : type->getContainedAutoType();
    return deduced && deduced->isDecltypeAuto();
}

// `decltype(auto)` deduces the declared type of an unparenthesized variable or member access that initializes it or
// that a function with that return type returns, and a reference for the call that would replace it.
bool isDeducedAsDecltypeAuto(ASTContext &context, const Expr *expression) {
    DynTypedNode node = DynTypedNode::create(*expression);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return false;
        }
        if (const auto *variable = parents[0].get<VarDecl>()) {
            return variable->getTypeSourceInfo() && isDecltypeAuto(variable->getTypeSourceInfo()->getType());
        }
        const auto *parent = parents[0].get<Stmt>();
        if (isa_and_nonnull<ImplicitCastExpr, FullExpr, CXXConstructExpr>(parent)) {
            node = parents[0];
            continue;
        }
        if (!isa_and_nonnull<ReturnStmt>(parent)) {
            return false;
        }
        for (node = parents[0];;) {
            auto around = context.getParents(node);
            if (around.size() != 1) {
                return true;
            }
            if (const auto *lambda = around[0].get<LambdaExpr>()) {
                return isDecltypeAuto(lambda->getCallOperator()->getDeclaredReturnType());
            }
            if (const auto *function = around[0].get<FunctionDecl>()) {
                return isDecltypeAuto(function->getDeclaredReturnType());
            }
            node = around[0];
        }
    }
}

// An exception that reaches a function with a non-throwing exception specification ends the program, and whether the
// stack is unwound first is implementation-defined: clang destroys the objects of the functions it called, but not the
// function's own. An exception specification that is not worked out yet, such as a destructor's, may be non-throwing.
bool exceptionEndsTheProgramAt(const FunctionDecl *function) {
    if (function->hasAttr<NoThrowAttr>()) {
        return true;
    }
    const auto *prototype = function->getType()->getAs<FunctionProtoType>();
    if (!prototype) {
        return false;
    }
    switch (prototype->getExceptionSpecType()) {
    case EST_Unevaluated:
    case EST_Uninstantiated:
    case EST_Unparsed:
        return true;
    default:
        return prototype->isNothrow();
    }
}

// A local variable or temporary that is destroyed by a destructor or a cleanup when its scope is left.
SourceLocation firstObjectWithDestructor(ASTContext &context, const Stmt *statement) {
    struct Finder : RecursiveASTVisitor<Finder> {
        explicit Finder(ASTContext &context) : context(context) {}
        bool VisitVarDecl(VarDecl *variable) {
            if (variable->hasLocalStorage() &&
                (variable->needsDestruction(context) != QualType::DK_none || variable->hasAttr<CleanupAttr>())) {
                found = variable->getLocation();
            }
            return found.isInvalid();
        }
        bool VisitCXXBindTemporaryExpr(CXXBindTemporaryExpr *temporary) {
            found = temporary->getBeginLoc();
            return false;
        }
        ASTContext &context;
        SourceLocation found;
    } finder(context);
    finder.TraverseStmt(const_cast<Stmt *>(statement));
    return finder.found;
}

class SelectionAnalyzer : public RecursiveASTVisitor<SelectionAnalyzer> {
    using Base = RecursiveASTVisitor<SelectionAnalyzer>;

  public:
    SelectionAnalyzer(SelectionAnalysis &planner, ASTContext &context, bool isExpression)
        : planner_(planner), context_(context), isExpression_(isExpression) {}

    [[nodiscard]] bool shouldVisitImplicitCode() const { return true; }

    bool TraverseLambdaExpr(LambdaExpr *lambda) {
        for (const auto &capture : lambda->captures()) {
            if (capture.capturesVariable()) {
                const auto *variable = dyn_cast<VarDecl>(capture.getCapturedVar());
                if (variable && variable->hasLocalStorage() && !planner_.isInSelection(variable->getLocation())) {
                    planner_.breakPrecondition(codes::CapturedVariable,
                                               "A lambda in the selection captures `" + variable->getNameAsString() +
                                                   "`, which would then capture the parameter of the new " +
                                                   planner_.callable() + ".",
                                               capture.getLocation());
                }
            }
            if (capture.capturesThis()) {
                needsThis = true;
            }
        }
        auto *initializer = lambda->capture_init_begin();
        for (const auto &capture : lambda->captures()) {
            if (capture.capturesVariable() && cast<VarDecl>(capture.getCapturedVar())->isInitCapture()) {
                TraverseStmt(*initializer);
            }
            ++initializer;
        }
        ++nestedFunctionDepth_;
        bool result = TraverseStmt(lambda->getBody());
        --nestedFunctionDepth_;
        return result;
    }

    bool TraverseUnaryExprOrTypeTraitExpr(UnaryExprOrTypeTraitExpr *expression) {
        return unevaluated([&] { return Base::TraverseUnaryExprOrTypeTraitExpr(expression); });
    }
    bool TraverseStaticAssertDecl(StaticAssertDecl *declaration) {
        ++staticAssertDepth_;
        bool result = Base::TraverseStaticAssertDecl(declaration);
        --staticAssertDepth_;
        return result;
    }
    bool TraverseConstantExpr(ConstantExpr *expression) {
        return constant([&] { return Base::TraverseConstantExpr(expression); });
    }
    bool TraverseConstantArrayTypeLoc(ConstantArrayTypeLoc type, bool traverseQualifier) {
        return constant([&] { return Base::TraverseConstantArrayTypeLoc(type, traverseQualifier); });
    }
    bool TraverseTemplateArgumentLoc(const TemplateArgumentLoc &argument) {
        return constant([&] { return Base::TraverseTemplateArgumentLoc(argument); });
    }
    bool TraverseVarDecl(VarDecl *variable) {
        bool isInitializedAtCompileTime = variable->isUsableInConstantExpressions(context_) ||
                                          (variable->hasGlobalStorage() && variable->hasConstantInitialization());
        return isInitializedAtCompileTime ? constant([&] { return Base::TraverseVarDecl(variable); })
                                          : Base::TraverseVarDecl(variable);
    }
    bool TraverseCXXNoexceptExpr(CXXNoexceptExpr *expression) {
        return unevaluated([&] { return Base::TraverseCXXNoexceptExpr(expression); });
    }
    bool TraverseCXXTypeidExpr(CXXTypeidExpr *expression) {
        return unevaluated([&] { return Base::TraverseCXXTypeidExpr(expression); });
    }
    bool TraverseDecltypeTypeLoc(DecltypeTypeLoc type, bool traverseQualifier) {
        return unevaluated([&] { return Base::TraverseDecltypeTypeLoc(type, traverseQualifier); });
    }
    bool TraverseRequiresExpr(RequiresExpr *expression) {
        return unevaluated([&] { return Base::TraverseRequiresExpr(expression); });
    }

    bool TraverseForStmt(ForStmt *statement) {
        return loop([&] { return Base::TraverseForStmt(statement); });
    }
    bool TraverseWhileStmt(WhileStmt *statement) {
        return loop([&] { return Base::TraverseWhileStmt(statement); });
    }
    bool TraverseDoStmt(DoStmt *statement) {
        return loop([&] { return Base::TraverseDoStmt(statement); });
    }
    bool TraverseCXXForRangeStmt(CXXForRangeStmt *statement) {
        return loop([&] { return Base::TraverseCXXForRangeStmt(statement); });
    }
    bool TraverseSwitchStmt(SwitchStmt *statement) {
        ++switchDepth_;
        bool result = Base::TraverseSwitchStmt(statement);
        --switchDepth_;
        return result;
    }

    bool VisitCXXThisExpr(CXXThisExpr * /*unused*/) {
        needsThis = true;
        return true;
    }

    bool VisitDeclRefExpr(DeclRefExpr *reference) {
        if (const auto *binding = dyn_cast<BindingDecl>(reference->getDecl())) {
            if (!planner_.isInSelection(binding->getLocation())) {
                planner_.breakPrecondition(codes::TypeNotNameable,
                                           "The selection uses the structured binding `" + binding->getNameAsString() +
                                               "`, which can't be passed as a parameter.",
                                           reference->getLocation());
            }
            return true;
        }
        const auto *variable = dyn_cast<VarDecl>(reference->getDecl());
        if (!variable || !variable->hasLocalStorage() || planner_.isInSelection(variable->getLocation())) {
            return true;
        }
        if (reference->refersToEnclosingVariableOrCapture() || nestedFunctionDepth_ > 0) {
            planner_.breakPrecondition(codes::CapturedVariable,
                                       "`" + variable->getNameAsString() +
                                           "` is captured by an enclosing lambda, which the new " +
                                           planner_.callable() + " can't refer to.",
                                       reference->getLocation());
            return true;
        }
        if (staticAssertDepth_ > 0) {
            planner_.breakPrecondition(codes::UnsupportedContext,
                                       "`" + variable->getNameAsString() +
                                           "` is used in a `static_assert`, which needs a constant expression; in "
                                           "the new " +
                                           planner_.callable() + " it would be a parameter, which is not one.",
                                       reference->getLocation());
        }
        if (unevaluatedDepth_ > 0) {
            planner_.breakPrecondition(codes::UnevaluatedOperand,
                                       "`" + variable->getNameAsString() +
                                           "` is used in an unevaluated operand, such as `decltype`, where the "
                                           "parameter's type could differ from the variable's.",
                                       reference->getLocation());
        }
        if (isNarrowedByListInitialization(context_, reference)) {
            planner_.breakPrecondition(codes::TargetTypedExpression,
                                       "`" + variable->getNameAsString() +
                                           "` is part of a constant that braces narrow, which they allow only for a "
                                           "constant; in the new " +
                                           planner_.callable() + " it would be a parameter, which is not one.",
                                       reference->getLocation());
        }
        if (constantDepth_ > 0) {
            planner_.breakPrecondition(codes::ConstantEvaluation,
                                       "`" + variable->getNameAsString() +
                                           "` is used in what is evaluated at compile time, such as an array bound or "
                                           "the initializer of a constant; in the new " +
                                           planner_.callable() + " it would be a parameter, which is not a constant.",
                                       reference->getLocation());
        }
        if (isDeducedAsDecltypeAuto(context_, reference)) {
            planner_.breakPrecondition(codes::UnevaluatedOperand,
                                       "`" + variable->getNameAsString() +
                                           "` initializes a `decltype(auto)` variable, which gets the declared type "
                                           "of the variable; the parameter's type could differ from the variable's.",
                                       reference->getLocation());
        }
        if (std::ranges::find(variables, variable) == variables.end()) {
            variables.push_back(variable);
        }
        if (classifyUse(context_, reference) != VariableUse::Read) {
            notOnlyRead.insert(variable);
        }
        return true;
    }

    bool VisitStmt(Stmt *statement) {
        auto location = statement->getBeginLoc();
        // Also in a lambda or a local class: their names include the name of the function they are in.
        if (isa<SourceLocExpr, PredefinedExpr, CXXDefaultArgExpr, CXXDefaultInitExpr>(statement) &&
            containsSourceLocationBuiltin(statement)) {
            planner_.breakPrecondition(codes::FunctionNameObserved,
                                       "The selection observes the name or location of its function, such as with "
                                       "`__func__`, `__PRETTY_FUNCTION__` or `std::source_location::current()`, "
                                       "also in a lambda, a local class, a default argument or a default member "
                                       "initializer, which would change.",
                                       location);
        }
        if (nestedFunctionDepth_ > 0) {
            return true;
        }
        if (isFloatingPointOperationRewrittenAcrossStatements(context_, statement)) {
            planner_.breakPrecondition(codes::UnsupportedContext,
                                       "The selection has floating-point arithmetic that the compiler may fuse with "
                                       "or rearrange together with arithmetic in other statements, as with "
                                       "`-ffp-contract=fast` or `-ffast-math`; in the new " +
                                           planner_.callable() + " the result could be rounded differently.",
                                       location);
        }
        if (isa<CoreturnStmt>(statement) ||
            (isa<ReturnStmt>(statement) && !returnsOfTheCall.contains(cast<ReturnStmt>(statement)))) {
            breakControlFlow("`return`", location);
        } else if (isa<GotoStmt, IndirectGotoStmt>(statement)) {
            breakControlFlow("`goto`", location);
        } else if (const auto *assembly = dyn_cast<GCCAsmStmt>(statement); assembly && assembly->isAsmGoto()) {
            breakControlFlow("`asm goto`", location);
        } else if (isa<AsmStmt>(statement)) {
            planner_.breakPrecondition(codes::UnsupportedContext,
                                       "The selection has inline assembly, which can read the stack pointer, the "
                                       "frame or registers, which differ in the new " +
                                           planner_.callable() + ".",
                                       location);
        } else if (isa<LabelStmt, AddrLabelExpr>(statement)) {
            breakControlFlow("a label", location);
        } else if (isa<BreakStmt>(statement) && loopDepth_ == 0 && switchDepth_ == 0) {
            breakControlFlow("`break`", location);
        } else if (isa<ContinueStmt>(statement) && loopDepth_ == 0) {
            breakControlFlow("`continue`", location);
        } else if (isa<SwitchCase>(statement) && switchDepth_ == 0) {
            breakControlFlow("a `case` label", location);
        } else if (const auto *attributed = dyn_cast<AttributedStmt>(statement);
                   attributed && switchDepth_ == 0 && llvm::any_of(attributed->getAttrs(), [](const Attr *attribute) {
                       return isa<FallThroughAttr>(attribute);
                   })) {
            breakControlFlow("`[[fallthrough]]` to a `case` label", location);
        } else if (isa<CoroutineSuspendExpr>(statement)) {
            planner_.breakPrecondition(codes::ContainsCoroutineKeyword,
                                       "The selection contains `co_await` or `co_yield`, which would suspend the new " +
                                           planner_.callable() + " instead of the coroutine.",
                                       location);
        } else if (isExpression_ && (isa<CXXBindTemporaryExpr>(statement) ||
                                     (isa<MaterializeTemporaryExpr>(statement) &&
                                      (!resultCannotReferToTemporary() || !selectionIsWholeFullExpression ||
                                       isTemporaryThatCanKeepItsAddress(cast<MaterializeTemporaryExpr>(statement)))))) {
            planner_.breakPrecondition(codes::TemporaryLifetime,
                                       "The selection creates a temporary object, which would be destroyed when the " +
                                           planner_.callable() +
                                           " returns instead of at the end of the full-expression.",
                                       location);
        }
        if (const auto *call = dyn_cast<CallExpr>(statement); call && dependsOnTheStackFrameItIsCalledIn(call)) {
            planner_.breakPrecondition(codes::UnsupportedContext,
                                       "The selection calls `" + call->getDirectCallee()->getNameAsString() +
                                           "`, which depends on the stack frame it is called in; that would be the "
                                           "frame of the new " +
                                           planner_.callable() + ".",
                                       location);
        }
        if (const auto *call = dyn_cast<CallExpr>(statement); call && asksWhatTheCompilerKnowsAboutItsArgument(call)) {
            planner_.breakPrecondition(codes::UnsupportedContext,
                                       "The selection calls `" + call->getDirectCallee()->getNameAsString() +
                                           "`, whose result depends on what the compiler knows about its argument "
                                           "where it is called; in the new " +
                                           planner_.callable() + " a local constant would be a parameter.",
                                       location);
        }
        return true;
    }

    std::vector<const VarDecl *> variables;
    std::set<const VarDecl *> notOnlyRead;
    std::set<const ReturnStmt *> returnsOfTheCall; // those that the call makes the enclosing function do
    bool needsThis = false;
    const Expr *selectedExpression = nullptr;
    bool selectionIsWholeFullExpression = false;

  private:
    // A temporary with a trivial destructor is destroyed unobservably, unless the result can point or refer to it.
    [[nodiscard]] bool resultCannotReferToTemporary() const {
        if (!selectedExpression || !selectedExpression->isPRValue()) {
            return false;
        }
        auto type = selectedExpression->getType();
        return type->isVoidType() || type->isArithmeticType() || type->isEnumeralType();
    }

    template <class Traverse> bool unevaluated(Traverse traverse) {
        ++unevaluatedDepth_;
        bool result = traverse();
        --unevaluatedDepth_;
        return result;
    }

    template <class Traverse> bool constant(Traverse traverse) {
        ++constantDepth_;
        bool result = traverse();
        --constantDepth_;
        return result;
    }

    template <class Traverse> bool loop(Traverse traverse) {
        ++loopDepth_;
        bool result = traverse();
        --loopDepth_;
        return result;
    }

    void breakControlFlow(const std::string &what, SourceLocation location) {
        planner_.breakPrecondition(codes::NonLocalControlFlow,
                                   "The selection contains " + what + ", which would leave the new " +
                                       planner_.callable() + " instead of the enclosing code.",
                                   location);
    }

    SelectionAnalysis &planner_;
    ASTContext &context_;
    bool isExpression_;
    int nestedFunctionDepth_ = 0;
    int unevaluatedDepth_ = 0;
    int staticAssertDepth_ = 0;
    int constantDepth_ = 0;
    int loopDepth_ = 0;
    int switchDepth_ = 0;
};

// A local declared without an initializer may have no value where the selection is; copying it would read it, which
// the selection may not do.
bool isScalarPassedByValueSafely(const VarDecl *variable) {
    auto type = variable->getType();
    bool hasValueFromItsDeclaration = isa<ParmVarDecl>(variable) || variable->hasInit();
    return !type->isReferenceType() && type->isScalarType() && !type.isVolatileQualified() &&
           hasValueFromItsDeclaration;
}

bool isAliasDeclaredInTemplateSpecialization(QualType type) {
    const auto *alias = dyn_cast<TypedefType>(type.getTypePtr());
    if (!alias) {
        return false;
    }
    for (const DeclContext *scope = alias->getDecl()->getDeclContext(); scope; scope = scope->getParent()) {
        const auto *record = dyn_cast<CXXRecordDecl>(scope);
        if (record && (isa<ClassTemplateSpecializationDecl>(record) || record->getDescribedClassTemplate())) {
            return true;
        }
    }
    return false;
}

// The type that aliases declared in class templates or their specializations stand for.
QualType withoutAliasesDeclaredInTemplateSpecializations(ASTContext &context, QualType type) {
    auto qualifiers = type.getLocalQualifiers();
    QualType step = type.getLocalUnqualifiedType();
    bool found = false;
    while (true) {
        if (isAliasDeclaredInTemplateSpecialization(step)) {
            found = true;
        } else if (found) {
            break;
        }
        auto next = step.getSingleStepDesugaredType(context);
        if (next == step) {
            break;
        }
        qualifiers += next.getLocalQualifiers();
        step = next.getLocalUnqualifiedType();
    }
    return found ? context.getQualifiedType(step, qualifiers) : type;
}

// The alias that the type is written as, with the qualifiers around it, when a class template specialization or a class
// in one declares it, as `size_type` in `std::vector<int>::size_type`.
const TypedefNameDecl *aliasDeclaredInTemplateSpecialization(ASTContext &context, QualType type,
                                                             Qualifiers &qualifiers) {
    qualifiers = type.getLocalQualifiers();
    QualType step = type.getLocalUnqualifiedType();
    while (true) {
        if (const auto *alias = dyn_cast<TypedefType>(step.getTypePtr())) {
            return isAliasDeclaredInTemplateSpecialization(step) ? alias->getDecl() : nullptr;
        }
        auto next = step.getSingleStepDesugaredType(context);
        if (next == step) {
            return nullptr;
        }
        qualifiers += next.getLocalQualifiers();
        step = next.getLocalUnqualifiedType();
    }
}

// The specialization as a program writes it, such as `std::vector<int>`: its template's qualified name and its template
// arguments up to the defaults that follow them, each fully qualified. Printing the specialization's type instead
// writes a default as the template declares it, such as `std::allocator<_Tp>`.
std::optional<std::string> nameOfSpecialization(ASTContext &context,
                                                const ClassTemplateSpecializationDecl *specialization,
                                                const PrintingPolicy &policy) {
    if (!specialization->getDeclContext()->isFileContext()) {
        return std::nullopt;
    }
    auto arguments = specialization->getTemplateArgs().asArray();
    while (!arguments.empty() && arguments.back().getIsDefaulted()) {
        arguments = arguments.drop_back();
    }
    std::string written;
    llvm::raw_string_ostream out(written);
    specialization->getSpecializedTemplate()->printQualifiedName(out, policy);
    out << '<';
    for (size_t index = 0; index < arguments.size(); ++index) {
        const auto &argument = arguments[index];
        if (index > 0) {
            out << ", ";
        }
        if (argument.getKind() == TemplateArgument::Type) {
            out << TypeName::getFullyQualifiedType(argument.getAsType(), context, /*WithGlobalNsPrefix=*/false)
                       .getAsString(policy);
        } else if (argument.getKind() == TemplateArgument::Integral) {
            argument.print(policy, out, /*IncludeType=*/true);
        } else {
            return std::nullopt;
        }
    }
    out << '>';
    return written;
}

// Whether a name in the namespace, or in one that it reaches by using-directives, as it does an unnamed namespace, is
// one that `isOther` accepts.
bool namespaceFinds(const DeclContext *space, const IdentifierInfo *name,
                    const std::function<bool(const NamedDecl *)> &isOther, std::set<const DeclContext *> &visited) {
    if (!visited.insert(space->getPrimaryContext()).second) {
        return false;
    }
    return llvm::any_of(space->lookup(DeclarationName(name)), isOther) ||
           llvm::any_of(space->using_directives(), [&](const UsingDirectiveDecl *directive) {
               return namespaceFinds(directive->getNominatedNamespace(), name, isOther, visited);
           });
}

// A declaration that `name` finds in the scope other than `meant`, also through a base class of a class, a
// using-directive, or anywhere in the body of a function.
bool scopeFindsOtherThan(const DeclContext *scope, const IdentifierInfo *name, const NamedDecl *meant) {
    auto isOther = [&](const NamedDecl *found) {
        if (const auto *shadow = dyn_cast<UsingShadowDecl>(found)) {
            found = shadow->getTargetDecl();
        }
        if (const auto *record = dyn_cast<CXXRecordDecl>(found); record && record->isInjectedClassName()) {
            found = cast<NamedDecl>(record->getDeclContext());
        }
        return found->getCanonicalDecl() != meant->getCanonicalDecl();
    };
    std::set<const DeclContext *> visited;
    if (const auto *function = dyn_cast<FunctionDecl>(scope)) {
        struct Finder : RecursiveASTVisitor<Finder> {
            const IdentifierInfo *name = nullptr;
            std::function<bool(const NamedDecl *)> isOther;
            std::set<const DeclContext *> visited;
            bool found = false;
            bool VisitUsingDirectiveDecl(UsingDirectiveDecl *directive) {
                found = found || namespaceFinds(directive->getNominatedNamespace(), name, isOther, visited);
                return true;
            }
            bool VisitNamedDecl(NamedDecl *declaration) {
                found = found || (declaration->getIdentifier() == name && isOther(declaration));
                return true;
            }
        } finder;
        finder.name = name;
        finder.isOther = isOther;
        finder.TraverseDecl(const_cast<FunctionDecl *>(function));
        return finder.found;
    }
    if (!isa<NamespaceDecl, CXXRecordDecl>(scope)) {
        return false;
    }
    if (isa<NamespaceDecl>(scope)) {
        return namespaceFinds(scope, name, isOther, visited);
    }
    auto findsOther = [&](const DeclContext *context) {
        return llvm::any_of(context->lookup(DeclarationName(name)), isOther);
    };
    if (findsOther(scope)) {
        return true;
    }
    if (const auto *record = cast<CXXRecordDecl>(scope); record->hasDefinition()) {
        bool found = false;
        record->getDefinition()->forallBases([&](const CXXRecordDecl *base) {
            found = found || findsOther(base);
            return true;
        });
        return found;
    }
    return false;
}

// A type written out in full names each entity it is made of qualified from the global namespace, but without the
// leading `::`, such as `std::string`, `T` or `M::T`. A declaration of the first of those names in a scope around
// the function, such as another `T` in an enclosing namespace or class, hides the entity there.
bool firstNameIsHiddenAround(QualType type, const FunctionDecl *function) {
    struct Collector : RecursiveASTVisitor<Collector> {
        std::vector<const NamedDecl *> outermost;
        void add(const NamedDecl *declaration) {
            if (!declaration) {
                return;
            }
            const NamedDecl *written = declaration;
            const NamedDecl *topmost = declaration;
            for (const DeclContext *context = declaration->getDeclContext(); !context->isTranslationUnit();
                 context = context->getParent()) {
                const auto *named = dyn_cast<NamedDecl>(context);
                if (!named) {
                    continue;
                }
                topmost = named;
                const auto *space = dyn_cast<NamespaceDecl>(named);
                if (!space || (!space->isAnonymousNamespace() && !space->isInline())) {
                    written = named;
                }
            }
            outermost.push_back(written);
            outermost.push_back(topmost);
        }
        bool VisitTagType(TagType *type) {
            add(type->getDecl());
            return true;
        }
        bool VisitTypedefType(TypedefType *type) {
            add(type->getDecl());
            return true;
        }
        bool VisitUsingType(UsingType *type) {
            add(type->getDecl());
            return true;
        }
        bool VisitInjectedClassNameType(InjectedClassNameType *type) {
            add(type->getDecl());
            return true;
        }
        bool VisitTemplateSpecializationType(TemplateSpecializationType *type) {
            add(type->getTemplateName().getAsTemplateDecl());
            return true;
        }
    } collector;
    collector.TraverseType(type);
    for (const auto *declaration : collector.outermost) {
        const auto *name = declaration->getIdentifier();
        if (!name) {
            continue;
        }
        for (const DeclContext *start :
             {static_cast<const DeclContext *>(function), function->getLexicalDeclContext()}) {
            for (const DeclContext *scope = start; scope && !scope->isTranslationUnit(); scope = scope->getParent()) {
                if (scopeFindsOtherThan(scope, name, declaration)) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool containsUnnameableType(QualType type) {
    type = type.getNonReferenceType();
    if (type->isVariablyModifiedType()) {
        return true;
    }
    while (true) {
        if (const auto *array = type->getAsArrayTypeUnsafe()) {
            type = array->getElementType();
        } else if (type->isPointerType()) {
            type = type->getPointeeType();
        } else {
            break;
        }
    }
    if (const auto *tag = type->getAsTagDecl()) {
        if (const auto *record = dyn_cast<CXXRecordDecl>(tag); record && record->isLambda()) {
            return true;
        }
        if (!tag->getIdentifier() && !tag->getTypedefNameForAnonDecl()) {
            return true;
        }
        if (tag->getDeclContext()->isFunctionOrMethod()) {
            return true;
        }
    }
    return false;
}

} // namespace

bool constructionCanKeepItsAddress(const Expr *initializer) {
    if (!initializer || !initializer->getType()->getBaseElementTypeUnsafe()->isRecordType()) {
        return false;
    }
    struct Finder : RecursiveASTVisitor<Finder> {
        bool found = false;
        bool TraverseLambdaExpr(LambdaExpr *lambda) {
            for (auto *initializer : lambda->capture_inits()) {
                if (initializer) {
                    TraverseStmt(initializer);
                }
            }
            return true;
        }
        bool VisitCXXConstructExpr(CXXConstructExpr *construction) {
            found = found || !construction->getConstructor()->isTrivial();
            return true;
        }
        bool VisitCXXDefaultInitExpr(CXXDefaultInitExpr * /*unused*/) {
            found = true;
            return true;
        }
        bool VisitCallExpr(CallExpr *call) {
            found = found || call->getType()->isRecordType();
            return true;
        }
    } finder;
    finder.TraverseStmt(const_cast<Expr *>(initializer));
    return finder.found;
}

SelectionAnalysis::SelectionAnalysis(const Workspace &workspace, std::string file, Position from, Position to,
                                     std::string callable)
    : workspace_(workspace), requestedFile_(std::move(file)), from_(from), to_(to), callable_(std::move(callable)) {}

void SelectionAnalysis::breakPrecondition(const char *code, std::string message, SourceLocation location,
                                          std::string suggestion) {
    if (brokenPrecondition_) {
        return;
    }
    std::optional<FileRange> range;
    if (location.isValid() && context_) {
        if (auto offset =
                fileOffsetOf(context_->getSourceManager(), context_->getSourceManager().getExpansionLoc(location))) {
            range = rangeOf(workspace_, *offset);
        }
    }
    if (!range) {
        range = rangeOf(workspace_, FileOffset{.file = file_, .offset = start_}, end_ - start_);
    }
    brokenPrecondition_ = makeRefusal(code, std::move(message), range, std::move(suggestion));
}

bool SelectionAnalysis::isInSelection(SourceLocation location) const {
    auto offset = fileOffsetOf(context_->getSourceManager(), context_->getSourceManager().getExpansionLoc(location));
    return offset && offset->file == file_ && start_ <= offset->offset && offset->offset < end_;
}

std::optional<RefusalReason> SelectionAnalysis::parseAndCollect() {
    parsed_ = parse(workspace_, {});
    if (!parsed_.parsedEveryTranslationUnit || !parsed_.errors.empty()) {
        std::string firstError = parsed_.errors.empty() ? "a translation unit could not be parsed" : parsed_.errors[0];
        return makeRefusal(codes::InputHasErrors,
                           "The workspace must compile before it can be refactored; " + firstError + ".");
    }
    translationUnits_ = collectBindings(workspace_, parsed_);
    return std::nullopt;
}

std::optional<RefusalReason> SelectionAnalysis::findSelection() {
    file_ = workspace_.absolutePath(requestedFile_);
    auto text = workspace_.read(file_);
    if (!text) {
        llvm::consumeError(text.takeError());
        return makeRefusal(codes::InvalidLocation, "Cannot read " + requestedFile_ + ".");
    }
    text_ = *text;
    auto from = offsetOfPosition(text_, from_);
    auto to = offsetOfPosition(text_, to_);
    if (!from || !to || *from >= *to) {
        return makeRefusal(codes::InvalidLocation, "The selection is not a range in the file.");
    }
    start_ = *from;
    end_ = *to;
    while (start_ < end_ && isspace(static_cast<unsigned char>(text_[start_]))) {
        ++start_;
    }
    while (end_ > start_ && isspace(static_cast<unsigned char>(text_[end_ - 1]))) {
        --end_;
    }
    for (auto &unit : translationUnits_) {
        if (unit.timesCompiled(file_, start_) == 0) {
            continue;
        }
        SelectionFinder finder(unit.unit->getASTContext(), file_, start_, end_);
        finder.TraverseDecl(unit.unit->getASTContext().getTranslationUnitDecl());
        if (finder.expression_ || finder.block_) {
            unit_ = &unit;
            context_ = &unit.unit->getASTContext();
            expression_ = finder.block_ ? nullptr : finder.expression_;
            block_ = finder.block_;
            statements_ = finder.statements_;
            selectionEndsBlock_ = finder.endsBlock_;
            return std::nullopt;
        }
        break;
    }
    return makeRefusal(codes::InvalidSelection,
                       "The selection is not exactly one expression, or whole statements of one block.",
                       rangeOf(workspace_, FileOffset{.file = file_, .offset = start_}, end_ - start_),
                       "Select a complete expression, or complete statements.");
}

void SelectionAnalysis::checkContext() {
    DynTypedNode node = expression_ ? DynTypedNode::create(*expression_) : DynTypedNode::create(*block_);
    auto refuseContext = [&](std::string message) { breakPrecondition(codes::UnsupportedContext, std::move(message)); };
    while (true) {
        auto parents = context_->getParents(node);
        if (parents.size() != 1) {
            refuseContext("The selection is not inside the body of a function.");
            return;
        }
        auto parent = parents[0];
        if (const auto *function = parent.get<FunctionDecl>()) {
            if (node.get<Stmt>() != function->getBody()) {
                refuseContext("The selection is not inside the body of the function.");
                return;
            }
            if (function->isDependentContext() || function->isTemplateInstantiation()) {
                refuseContext("The selection is inside a template, which the tool does not support yet.");
                return;
            }
            enclosingBody_ = function->getBody();
            enclosingFunction_ = function;
            return;
        }
        if (const auto *lambda = parent.get<LambdaExpr>()) {
            if (node.get<Stmt>() != lambda->getBody()) {
                refuseContext("The selection is in a lambda's captures.");
                return;
            }
            if (lambda->getCallOperator()->isDependentContext()) {
                refuseContext("The selection is inside a generic lambda or a template.");
                return;
            }
            enclosingBody_ = lambda->getBody();
            enclosingFunction_ = lambda->getCallOperator();
            return;
        }
        if (const auto *statement = parent.get<Stmt>()) {
            if (isa<UnaryExprOrTypeTraitExpr, CXXNoexceptExpr, RequiresExpr>(statement) ||
                (isa<CXXTypeidExpr>(statement) && !cast<CXXTypeidExpr>(statement)->isPotentiallyEvaluated())) {
                breakPrecondition(codes::UnevaluatedOperand, "The selection is in an unevaluated operand.");
                return;
            }
            if (isa<ConstantExpr>(statement)) {
                refuseContext("The selection is in a constant expression, such as a `case` label.");
                return;
            }
            if (const auto *ifStatement = dyn_cast<IfStmt>(statement);
                ifStatement && ifStatement->isConstexpr() && node.get<Stmt>() == ifStatement->getCond()) {
                refuseContext("The selection is the condition of `if constexpr`.");
                return;
            }
            if (isa<CoroutineBodyStmt>(statement)) {
                breakPrecondition(codes::ContainsCoroutineKeyword, "The selection is in a coroutine.");
                return;
            }
            if (const auto *call = dyn_cast<CallExpr>(statement);
                call && asksWhatTheCompilerKnowsAboutItsArgument(call)) {
                refuseContext("The selection is in an argument of `__builtin_constant_p` or an object-size builtin, "
                              "which answers what the compiler can prove about the argument there; it can prove less "
                              "about a call of the new " +
                              callable_ + ".");
            }
            if (const auto *loop = dyn_cast<CXXForRangeStmt>(statement);
                loop && (node.get<Stmt>() == loop->getRangeInit() || node.get<Stmt>() == loop->getRangeStmt())) {
                refuseContext("The selection is in the range of a range-based `for`, which the loop binds to "
                              "variables that the tool does not follow.");
                return;
            }
            node = parent;
            continue;
        }
        if (const auto *variable = parent.get<VarDecl>()) {
            if (!variable->hasLocalStorage() || variable->isConstexpr()) {
                refuseContext("The selection initializes a static or constexpr variable, whose initialization "
                              "could stop being constant.");
                return;
            }
            if (isFoldedByTheCompiler(*context_, variable)) {
                refuseContext("The selection initializes `" + variable->getNameAsString() +
                              "`, whose type is const and whose value the compiler can work out, so it uses `" +
                              variable->getNameAsString() +
                              "` as a constant, as in an array bound or `__builtin_constant_p`; it may not work out "
                              "a call of the new " +
                              callable_ + ".");
            }
            node = parent;
            continue;
        }
        refuseContext("The selection is not inside the body of a function.");
        return;
    }
}

void SelectionAnalysis::checkPreprocessor() {
    auto selected = llvm::StringRef(text_).substr(start_, end_ - start_);
    if (hasPreprocessorDirective(selected)) {
        breakPrecondition(codes::MacroInvolved, "The selection contains a preprocessor directive.");
    }
    auto overlaps = [&](const std::map<std::string, std::vector<std::pair<unsigned, unsigned>>> &ranges) {
        auto found = ranges.find(file_);
        if (found == ranges.end()) {
            return false;
        }
        return llvm::any_of(found->second,
                            [&](const auto &range) { return range.first < end_ && start_ < range.second; });
    };
    for (const auto &unit : translationUnits_) {
        if (overlaps(unit.macroExpansionRanges)) {
            breakPrecondition(codes::MacroInvolved,
                              "The selection uses a macro, whose expansion could depend on where it is.");
        }
        if (overlaps(unit.skippedRanges)) {
            breakPrecondition(codes::PreprocessorRegion, "The selection contains a region that `#if` skips.");
        }
    }
}

void SelectionAnalysis::checkExpressionSelection() {
    const auto *expression = expression_;
    if (isa<InitListExpr>(ignoringParens(expression))) {
        breakPrecondition(codes::InvalidSelection, "A braced initializer list is not an expression.");
    }
    if (expression->hasPlaceholderType() || expression->getType()->isFunctionType()) {
        breakPrecondition(codes::TargetTypedExpression,
                          "The selection names a function or an overload set, whose meaning depends on its use.");
    }
    if (const auto *record = expression->getType()->getAsCXXRecordDecl(); record && expression->isPRValue() &&
                                                                          record->canPassInRegisters() &&
                                                                          constructionCanKeepItsAddress(expression)) {
        breakPrecondition(codes::TemporaryLifetime,
                          "The selection constructs an object by code that could keep its address, and a " + callable_ +
                              " may return an object of its type in registers, as a copy at another address.");
    }
    if (const auto *address = dyn_cast_or_null<UnaryOperator>(parentIgnoringParens(*context_, expression));
        address && address->getOpcode() == UO_AddrOf && address->getType()->isMemberPointerType()) {
        breakPrecondition(codes::TargetTypedExpression,
                          "The selection names a member that `&` makes a pointer to member of; a call can't.");
    }
    if (isFloatingPointMultiplication(expression) && isOperandOfAddition(*context_, expression)) {
        breakPrecondition(codes::UnsupportedContext,
                          "The selection is a floating-point multiplication that the addition or subtraction around "
                          "it can fuse with it into one operation, rounded once; the result of a call is rounded "
                          "before it is added.");
    }
    if (isInConditionThatDecidesAFusion(*context_, expression)) {
        breakPrecondition(codes::UnsupportedContext,
                          "The selection is in the condition of a conditional expression whose floating-point "
                          "multiplication the addition or subtraction around it can fuse with, rounded once, when the "
                          "compiler works out the condition; it does not work out a call.");
    }
    if (isa<CXXThrowExpr>(ignoringParens(expression)) &&
        isa_and_nonnull<AbstractConditionalOperator>(parentIgnoringParens(*context_, expression))) {
        breakPrecondition(codes::TargetTypedExpression,
                          "The selection is a throw-expression in a conditional expression, whose other operand may "
                          "have any type only because this one is a throw-expression; a call is not one.");
    }
    if (expression->refersToBitField()) {
        breakPrecondition(codes::BitField,
                          "The selection is a bit-field, which a " + callable_ + " can't return by reference.");
    }
    if (expression->refersToVectorElement() || expression->refersToMatrixElement()) {
        breakPrecondition(codes::BitField, "The selection is an element of a vector or matrix type, which a " +
                                               callable_ + " can't return by reference.");
    }
    if (!context_->getLangOpts().CPlusPlus17 && expression->isPRValue() && expression->getType()->isRecordType()) {
        breakPrecondition(codes::TemporaryLifetime,
                          "Before C++17, the object the " + callable_ +
                              " returns may be copied or moved, and the copy destroyed, where the selection "
                              "constructs it in place.");
    }
    const auto *parent = parentIgnoringParens(*context_, expression);
    if (const auto *cast = dyn_cast_or_null<ImplicitCastExpr>(parent)) {
        auto kind = cast->getCastKind();
        if (kind == CK_NullToPointer || kind == CK_NullToMemberPointer) {
            breakPrecondition(codes::TargetTypedExpression, "The selection is a null pointer constant, which a " +
                                                                callable_ + " would return as a number.");
        }
    }
    if (isa<StringLiteral>(ignoringParens(expression)) &&
        !(isa_and_nonnull<ImplicitCastExpr>(parent) &&
          cast<ImplicitCastExpr>(parent)->getCastKind() == CK_ArrayToPointerDecay)) {
        breakPrecondition(codes::TargetTypedExpression, "The selected string literal initializes an array.");
    }
    if (expression->isGLValue() && expression->getType().isVolatileQualified()) {
        breakPrecondition(codes::TargetTypedExpression,
                          "The selection is a volatile object; whether naming it reads it depends on how it is used, "
                          "and a call that returns a reference to it is not read in the same places.");
    }
    if (expression->isGLValue()) {
        std::vector<const Expr *> results;
        collectPotentialResults(expression, results);
        for (const auto *result : results) {
            const auto *reference = dyn_cast<DeclRefExpr>(result);
            const auto *member = dyn_cast<MemberExpr>(result);
            if ((reference && reference->isNonOdrUse() == NOUR_Constant) ||
                (member && member->isNonOdrUse() == NOUR_Constant)) {
                const ValueDecl *constant = reference ? reference->getDecl() : member->getMemberDecl();
                breakPrecondition(codes::TargetTypedExpression,
                                  "The selection names the constant `" + constant->getNameAsString() +
                                      "`, which is only read here and so needs no definition; a call that returns "
                                      "a reference to it would need one.",
                                  result->getExprLoc());
            }
        }
    }
    if (isa<DeclRefExpr, MemberExpr>(expression->IgnoreImplicit()) && expression->isGLValue() &&
        isDeducedAsDecltypeAuto(*context_, expression)) {
        breakPrecondition(
            codes::TargetTypedExpression,
            "The selection is a variable or member that `decltype(auto)` deduces the declared type of; it "
            "would deduce a reference from a call that returns it.");
    }
    if (isMovedFromByReturnOrThrow(*context_, expression)) {
        breakPrecondition(codes::TargetTypedExpression,
                          "The selection is a local variable that `return` or `throw` moves from; a call that "
                          "returns a reference to it would be copied instead.");
    }
    if (expression->isPRValue() && expression->getType()->isRecordType() && expression->getType().hasQualifiers()) {
        breakPrecondition(codes::TypeNotNameable, "The selection is a cv-qualified class prvalue, whose qualifiers a " +
                                                      callable_ + " would drop.");
    }
}

void SelectionAnalysis::checkUnwindingInFunctionThatDoesNotThrow() {
    if (!enclosingFunction_ || !exceptionEndsTheProgramAt(enclosingFunction_)) {
        return;
    }
    std::vector<const Stmt *> selected = statements_;
    if (expression_) {
        selected.push_back(expression_);
    }
    for (const auto *statement : selected) {
        if (auto location = firstObjectWithDestructor(*context_, statement); location.isValid()) {
            breakPrecondition(codes::DestructorTiming,
                              "The enclosing function does not throw, so an exception that reaches it ends the "
                              "program, and clang does not destroy the function's objects first; an object of the "
                              "selection would be destroyed while the exception leaves the new " +
                                  callable_ + ".",
                              location);
            return;
        }
    }
}

void SelectionAnalysis::checkStatementSelection() {
    if (selectionEndsBlock_ && isa_and_nonnull<StmtExpr>(parentIgnoringParens(*context_, block_))) {
        breakPrecondition(codes::UnsupportedContext,
                          "The selection ends a statement expression, whose last statement gives it its value.");
    }
    AliasFinder aliases(*context_);
    for (const auto *statement : statements_) {
        aliases.TraverseStmt(const_cast<Stmt *>(statement));
    }
    for (const auto *statement : statements_) {
        const auto *declarations = dyn_cast<DeclStmt>(statement);
        if (!declarations) {
            continue;
        }
        for (const auto *declaration : declarations->decls()) {
            const auto *named = dyn_cast<NamedDecl>(declaration);
            if (!named) {
                continue;
            }
            if (isa<UsingDirectiveDecl, UsingDecl, UsingEnumDecl>(named) && !selectionEndsBlock_) {
                breakPrecondition(codes::DeclarationEscapes,
                                  "The selection has a `using` declaration or directive, which the code after it "
                                  "could rely on, so it can't move into the " +
                                      callable_ + ".",
                                  named->getLocation());
            }
            std::vector<const NamedDecl *> declared{named};
            if (const auto *enumeration = dyn_cast<EnumDecl>(named); enumeration && !enumeration->isScoped()) {
                for (const auto *enumerator : enumeration->enumerators()) {
                    declared.push_back(enumerator);
                }
            }
            for (const auto *escaping : declared) {
                auto identity = identityOf(escaping);
                for (const auto &[key, identities] : unit_->bindings) {
                    if (identities.contains(identity) && key.location.file == file_ &&
                        (key.location.offset < start_ || key.location.offset >= end_)) {
                        breakPrecondition(codes::DeclarationEscapes,
                                          "`" + escaping->getNameAsString() +
                                              "` is declared in the selection and used after it, so it can't move "
                                              "into the " +
                                              callable_ + ".",
                                          escaping->getLocation());
                    }
                }
            }
            const auto *variable = dyn_cast<VarDecl>(named);
            if (!variable || selectionEndsBlock_) {
                continue;
            }
            bool extendsTemporary = false;
            if (variable->getType()->isReferenceType() && variable->getInit()) {
                const auto *initializer = variable->getInit()->IgnoreImplicit();
                extendsTemporary = isa<MaterializeTemporaryExpr>(variable->getInit()) ||
                                   isa<MaterializeTemporaryExpr>(initializer) || variable->getInit()->isPRValue();
                if (const auto *cleanups = dyn_cast<ExprWithCleanups>(variable->getInit())) {
                    extendsTemporary = extendsTemporary || isa<MaterializeTemporaryExpr>(cleanups->getSubExpr());
                }
            }
            if (variable->needsDestruction(*context_) || extendsTemporary || variable->hasAttr<CleanupAttr>()) {
                breakPrecondition(codes::DestructorTiming,
                                  "`" + variable->getNameAsString() + "` would be destroyed when the " + callable_ +
                                      " returns, before the rest of its block runs.",
                                  variable->getLocation(), "Extend the selection to the end of the block.");
            } else if (aliases.aliased.contains(variable)) {
                breakPrecondition(codes::DestructorTiming,
                                  "`" + variable->getNameAsString() +
                                      "` is referred to by a pointer or reference that could outlive the " + callable_ +
                                      ", whose return ends its lifetime before the rest of its block runs.",
                                  variable->getLocation(), "Extend the selection to the end of the block.");
            } else if (variable->getType()->getBaseElementTypeUnsafe()->isRecordType() &&
                       constructionCanKeepItsAddress(variable->getInit())) {
                breakPrecondition(codes::DestructorTiming,
                                  "`" + variable->getNameAsString() +
                                      "` is constructed by code that could keep its address, which could outlive "
                                      "the " +
                                      callable_ + ", whose return ends its lifetime before the rest of its block runs.",
                                  variable->getLocation(), "Extend the selection to the end of the block.");
            }
        }
    }
    if (hasLiteralSpanningLines(llvm::StringRef(text_).substr(start_, end_ - start_))) {
        breakPrecondition(codes::UnsupportedContext,
                          "The selection has a literal that spans lines, which re-indenting would change.");
    }
}

namespace {

// An alias that is a private or protected member of a class can't be written where the new function is declared, as
// a free function; the type it stands for can.
bool mentionsAliasThatIsNotPublic(QualType type) {
    struct Finder : RecursiveASTVisitor<Finder> {
        bool found = false;
        bool VisitTypedefType(TypedefType *type) {
            auto access = type->getDecl()->getAccess();
            found = found || access == AS_private || access == AS_protected;
            return true;
        }
    } finder;
    finder.TraverseType(type);
    return finder.found;
}

} // namespace

bool SelectionAnalysis::mentionsTypeNamedByTheCompiler(QualType type) {
    struct Finder : RecursiveASTVisitor<Finder> {
        bool found = false;
        bool VisitPredefinedSugarType(PredefinedSugarType * /*unused*/) {
            found = true;
            return true;
        }
    } finder;
    finder.TraverseType(type);
    return finder.found;
}

namespace {

// What a type's written form names besides types: the locals in its template arguments, and whether an alias is in it.
struct WrittenTypeParts : RecursiveASTVisitor<WrittenTypeParts> {
    std::vector<const VarDecl *> locals;
    bool usesAlias = false;
    bool VisitDeclRefExpr(DeclRefExpr *reference) {
        if (const auto *variable = dyn_cast<VarDecl>(reference->getDecl()); variable && variable->isLocalVarDecl()) {
            locals.push_back(variable);
        }
        return true;
    }
    bool VisitTypedefType(TypedefType * /*unused*/) { return usesAlias = true; }
    bool VisitUsingType(UsingType *type) {
        usesAlias = usesAlias || isa<TypedefNameDecl>(type->getDecl()->getTargetDecl());
        return true;
    }
};

// Its value is written where it is declared, so it is the same on every target.
bool isInitializedByLiteral(const VarDecl *variable) {
    const Expr *value = variable->getInit() ? variable->getInit()->IgnoreParenImpCasts() : nullptr;
    if (const auto *sign = dyn_cast_or_null<UnaryOperator>(value); sign && sign->getOpcode() == UO_Minus) {
        value = sign->getSubExpr()->IgnoreParenImpCasts();
    }
    return isa_and_nonnull<IntegerLiteral, CharacterLiteral, CXXBoolLiteralExpr>(value);
}

} // namespace

std::optional<std::string> SelectionAnalysis::declarationOfType(QualType type, llvm::StringRef name) {
    if (containsUnnameableType(type) || mentionsTypeNamedByTheCompiler(type)) {
        return std::nullopt;
    }
    std::string referenceMark = type->isLValueReferenceType() ? " &" : type->isRValueReferenceType() ? " &&" : "";
    type = type.getNonReferenceType();
    if (mentionsAliasThatIsNotPublic(type)) {
        type = type.getCanonicalType();
    }
    // Where a declaration around the function hides a name the type is written with, the type is written from the
    // global namespace, with the qualifiers as written, such as `::T`; fully qualified printing leaves out the `::`.
    bool fromTheGlobalNamespace = enclosingFunction_ && firstNameIsHiddenAround(type, enclosingFunction_);
    auto policy = context_->getPrintingPolicy();
    policy.SuppressScope = false;
    policy.FullyQualifiedName = !fromTheGlobalNamespace;
    policy.SuppressUnwrittenScope = true;
    // Fully qualified printing drops the template arguments of the class template that declares an alias, as in
    // `std::vector::size_type`. An alias that a specialization declares, as it does where the alias depends on the
    // template arguments, is written after the specialization; the type it stands for is often an implementation's
    // internal name, or a different alias on each standard library. An alias that does not depend on them stays the
    // template's own, and is written as the type it stands for, the same for every specialization.
    Qualifiers qualifiers;
    const auto *alias = aliasDeclaredInTemplateSpecialization(*context_, type, qualifiers);
    if (alias && fromTheGlobalNamespace) {
        return std::nullopt;
    }
    const auto *specialization = alias ? dyn_cast<ClassTemplateSpecializationDecl>(alias->getDeclContext()) : nullptr;
    if (auto written = specialization ? nameOfSpecialization(*context_, specialization, policy) : std::nullopt) {
        std::string declaration = qualifiers.empty() ? "" : qualifiers.getAsString(policy) + " ";
        declaration += *written + "::" + alias->getNameAsString();
        if (!referenceMark.empty()) {
            declaration += referenceMark;
        } else if (!name.empty()) {
            declaration += ' ';
        }
        return declaration + name.str();
    }
    if (alias) {
        type = withoutAliasesDeclaredInTemplateSpecializations(*context_, type);
    }
    WrittenTypeParts parts;
    parts.TraverseType(type);
    bool callableSeesLocals = callable_ == "lambda";
    if (!callableSeesLocals && !parts.locals.empty()) {
        // The new callable does not see the local constants that the type names, so the type is written with their
        // values, which its canonical form has. That form would also replace each alias by what it is on this target.
        if (parts.usesAlias || !llvm::all_of(parts.locals, isInitializedByLiteral)) {
            return std::nullopt;
        }
        type = type.getCanonicalType();
    }
    auto qualified = TypeName::getFullyQualifiedType(type, *context_, fromTheGlobalNamespace);
    auto printed = qualified.getAsString(policy);
    if (llvm::StringRef(printed).contains("auto") || llvm::StringRef(printed).contains("decltype") ||
        llvm::StringRef(printed).contains("(lambda")) {
        qualified = TypeName::getFullyQualifiedType(type.getCanonicalType(), *context_, fromTheGlobalNamespace);
    }
    if (referenceMark == " &") {
        qualified = context_->getLValueReferenceType(qualified);
    } else if (referenceMark == " &&") {
        qualified = context_->getRValueReferenceType(qualified);
    }
    std::string declaration;
    llvm::raw_string_ostream out(declaration);
    qualified.print(out, policy, name);
    return out.str();
}

std::optional<std::string> SelectionAnalysis::typeForParameter(const VarDecl *variable, bool byReference) {
    auto type = variable->getType().getNonReferenceType();
    return declarationOfType(byReference ? context_->getLValueReferenceType(type) : type, variable->getName());
}

void SelectionAnalysis::analyzeVariables() {
    SelectionAnalyzer analyzer(*this, *context_, expression_ != nullptr);
    analyzer.selectedExpression = expression_;
    analyzer.returnsOfTheCall.insert(returns_.begin(), returns_.end());
    analyzer.selectionIsWholeFullExpression = expression_ && isWholeFullExpression(*context_, expression_);
    if (expression_) {
        analyzer.TraverseStmt(const_cast<Expr *>(expression_));
    } else {
        for (const auto *statement : statements_) {
            analyzer.TraverseStmt(const_cast<Stmt *>(statement));
        }
    }
    needsThis_ = analyzer.needsThis;
    AliasFinder aliases(*context_);
    if (enclosingBody_) {
        aliases.TraverseStmt(const_cast<Stmt *>(enclosingBody_));
    }
    // A member initializer of a constructor can keep the address of a parameter, or bind a member to it.
    if (const auto *constructor = dyn_cast_or_null<CXXConstructorDecl>(enclosingFunction_)) {
        for (const auto *initializer : constructor->inits()) {
            aliases.TraverseStmt(initializer->getInit());
        }
    }
    // A variable that the selected expression refers to as a whole is returned by reference, so it can't be a copy.
    std::set<const VarDecl *> referredToByTheResult;
    if (expression_ && expression_->isGLValue()) {
        std::vector<const Expr *> results;
        collectPotentialResults(expression_, results);
        for (const auto *result : results) {
            if (const auto *reference = dyn_cast<DeclRefExpr>(result)) {
                if (const auto *variable = dyn_cast<VarDecl>(reference->getDecl())) {
                    referredToByTheResult.insert(variable);
                }
            }
        }
    }
    passedVariables_ = analyzer.variables;
    for (const auto *variable : passedVariables_) {
        ExtractedParameter parameter;
        parameter.variable = variable;
        parameter.byReference = !isScalarPassedByValueSafely(variable) || aliases.aliased.contains(variable) ||
                                analyzer.notOnlyRead.contains(variable) || referredToByTheResult.contains(variable);
        auto declaration = typeForParameter(variable, parameter.byReference);
        if (!declaration) {
            breakPrecondition(codes::TypeNotNameable,
                              "The type of `" + variable->getNameAsString() + "` can't be written out.",
                              variable->getLocation());
            declaration = "auto &" + variable->getNameAsString();
        }
        parameter.declaration = *declaration;
        parameters_.push_back(parameter);
    }
    // The selected statements become the outermost block of the new function's body, where a declaration may not
    // have the name of a parameter.
    for (const auto *statement : statements_) {
        const auto *declarations = dyn_cast<DeclStmt>(statement);
        if (!declarations) {
            continue;
        }
        for (const auto *declaration : declarations->decls()) {
            std::vector<const NamedDecl *> declared{dyn_cast<NamedDecl>(declaration)};
            if (const auto *decomposition = dyn_cast<DecompositionDecl>(declaration)) {
                declared.assign(decomposition->bindings().begin(), decomposition->bindings().end());
            }
            for (const auto *named : declared) {
                if (named && named->getIdentifier() && llvm::any_of(parameters_, [&](const auto &parameter) {
                        return parameter.variable->getName() == named->getName();
                    })) {
                    breakPrecondition(codes::NameCollision,
                                      "`" + named->getNameAsString() +
                                          "` is declared in the selection after it uses another `" +
                                          named->getNameAsString() + "`, which would be a parameter of the new " +
                                          callable_ + " that this declaration would redeclare.",
                                      named->getLocation());
                }
            }
        }
    }
}

ConstantEvaluation SelectionAnalysis::constantEvaluationOfTheSelection(Surroundings surroundings) const {
    return expression_ ? constantEvaluationOf(*context_, {expression_}, surroundings)
                       : constantEvaluationOf(*context_, statements_, surroundings);
}

const VarDecl *SelectionAnalysis::constantInitializedByTheSelection() const {
    if (!expression_) {
        return nullptr;
    }
    DynTypedNode node = DynTypedNode::create(*expression_);
    while (true) {
        auto parents = context_->getParents(node);
        if (parents.size() != 1) {
            return nullptr;
        }
        if (const auto *variable = parents[0].get<VarDecl>()) {
            return variable->isUsableInConstantExpressions(*context_) ? variable : nullptr;
        }
        if (!parents[0].get<Expr>()) {
            return nullptr;
        }
        node = parents[0];
    }
}

std::optional<RefusalReason> SelectionAnalysis::analyzeSelection() {
    if (auto refusal = findSelection()) {
        if (!file_.empty() && end_ > start_) {
            checkPreprocessor();
        }
        return brokenPrecondition_ ? brokenPrecondition_ : refusal;
    }
    checkPreprocessor();
    checkContext();
    findReturns();
    if (expression_) {
        checkExpressionSelection();
    } else {
        checkStatementSelection();
    }
    checkUnwindingInFunctionThatDoesNotThrow();
    analyzeVariables();
    checkReturns();
    return std::nullopt;
}

std::optional<std::string> SelectionAnalysis::problemWithParameterTypes(const FunctionDecl *newCallable) const {
    if (newCallable->getNumParams() != parameters_.size()) {
        return "The new " + callable_ + " has another number of parameters.";
    }
    for (size_t index = 0; index < parameters_.size(); ++index) {
        auto type = parameters_[index].variable->getType().getNonReferenceType();
        if (parameters_[index].byReference) {
            type = context_->getLValueReferenceType(type);
        }
        auto expected = type.getCanonicalType().getAsString();
        auto actual = newCallable->getParamDecl(index)->getType().getCanonicalType().getAsString();
        if (expected != actual) {
            return "The parameter `" + parameters_[index].variable->getNameAsString() + "` has the type " + actual +
                   " instead of " + expected + ".";
        }
    }
    return std::nullopt;
}

} // namespace riktig
