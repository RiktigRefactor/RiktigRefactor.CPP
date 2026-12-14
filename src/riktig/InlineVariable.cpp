#include "InlineVariable.h"

#include "FunctionRefactoring.h"
#include "Independence.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "SourceText.h"
#include "Support.h"
#include "Verification.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"

#include <algorithm>
#include <set>

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

struct UseCollector : RecursiveASTVisitor<UseCollector> {
    const Decl *target = nullptr;
    std::vector<const DeclRefExpr *> uses;
    bool VisitDeclRefExpr(DeclRefExpr *reference) {
        if (reference->getDecl()->getCanonicalDecl() == target) {
            uses.push_back(reference);
        }
        return true;
    }
};

std::vector<const DeclRefExpr *> usesOf(const VarDecl *variable, const Stmt *scope) {
    UseCollector collector;
    collector.target = variable->getCanonicalDecl();
    collector.TraverseStmt(const_cast<Stmt *>(scope));
    return collector.uses;
}

struct InitializerHazards : RecursiveASTVisitor<InitializerHazards> {
    bool bindsTemporary = false;
    bool materializesTemporary = false;
    bool hasLambdaOrStatementExpression = false;
    bool readsVolatile = false;
    bool VisitCXXBindTemporaryExpr(CXXBindTemporaryExpr * /*unused*/) {
        bindsTemporary = true;
        return true;
    }
    bool VisitMaterializeTemporaryExpr(MaterializeTemporaryExpr * /*unused*/) {
        materializesTemporary = true;
        return true;
    }
    bool VisitLambdaExpr(LambdaExpr * /*unused*/) {
        hasLambdaOrStatementExpression = true;
        return true;
    }
    bool VisitStmtExpr(StmtExpr * /*unused*/) {
        hasLambdaOrStatementExpression = true;
        return true;
    }
    bool VisitExpr(Expr *expression) {
        if (expression->isGLValue() && expression->getType().isVolatileQualified()) {
            readsVolatile = true;
            return false;
        }
        return true;
    }
};

enum class UseKind { Read, DirectWrite, Other };

// A read is the use of the variable's value; a direct write is an assignment or increment of the variable itself;
// anything else (address taken, bound to a reference, named in sizeof) can show the variable's identity.
UseKind classifyUse(ASTContext &context, const DeclRefExpr *use) {
    DynTypedNode node = DynTypedNode::create(*use);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return UseKind::Other;
        }
        const DynTypedNode parent = parents[0];
        if (parent.get<ParenExpr>()) {
            node = parent;
            continue;
        }
        if (const auto *cast = parent.get<ImplicitCastExpr>()) {
            return cast->getCastKind() == CK_LValueToRValue ? UseKind::Read : UseKind::Other;
        }
        // The result of an assignment or of a prefix increment refers to the variable, and could alias it.
        if (const auto *binary = parent.get<BinaryOperator>()) {
            return binary->isAssignmentOp() && binary->getLHS() == node.get<Stmt>() &&
                           isWriteWhoseResultIsOnlyReadOrDiscarded(context, binary)
                       ? UseKind::DirectWrite
                       : UseKind::Other;
        }
        if (const auto *unary = parent.get<UnaryOperator>()) {
            return unary->isIncrementDecrementOp() && isWriteWhoseResultIsOnlyReadOrDiscarded(context, unary)
                       ? UseKind::DirectWrite
                       : UseKind::Other;
        }
        return UseKind::Other;
    }
}

bool isInsideLambda(ASTContext &context, const Stmt *statement) {
    DynTypedNode node = DynTypedNode::create(*statement);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return true;
        }
        const DynTypedNode parent = parents[0];
        if (parent.get<LambdaExpr>()) {
            return true;
        }
        if (parent.get<FunctionDecl>()) {
            return false;
        }
        node = parent;
    }
}

// Why a use cannot be replaced by a copy of the value, looking at what lies between it and the block.
std::optional<Refusal> contextProblemOfUse(ASTContext &context, const DeclRefExpr *use, const CompoundStmt *block) {
    DynTypedNode node = DynTypedNode::create(*use);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return Refusal{
                .code = codes::UnsupportedContext,
                .message = "A use is in a construct the tool cannot follow.",
            };
        }
        const DynTypedNode parent = parents[0];
        if (parent.get<CompoundStmt>() == block) {
            return std::nullopt;
        }
        if (const auto *typeLoc = parent.get<TypeLoc>()) {
            if (typeLoc->getTypeLocClass() == TypeLoc::Decltype) {
                return Refusal{
                    .code = codes::UnevaluatedOperand,
                    .message = "A use is inside decltype, which does not evaluate it.",
                };
            }
            return Refusal{
                .code = codes::UnsupportedContext,
                .message = "A use is part of a type, such as an array bound.",
            };
        }
        if (const auto *expression = parent.get<Expr>()) {
            if (isa<LambdaExpr, StmtExpr>(expression)) {
                return Refusal{
                    .code = codes::UnsupportedContext,
                    .message = "A use is inside a lambda or statement expression, where it may be evaluated at "
                               "another time or another number of times.",
                };
            }
            if (isa<UnaryExprOrTypeTraitExpr, CXXNoexceptExpr, CXXTypeidExpr, RequiresExpr, CXXFoldExpr>(expression)) {
                return Refusal{
                    .code = codes::UnevaluatedOperand,
                    .message = "A use is in an unevaluated operand such as sizeof.",
                };
            }
            if (const auto *call = dyn_cast<CallExpr>(expression);
                call && asksWhatTheCompilerKnowsAboutItsArgument(call)) {
                return Refusal{
                    .code = codes::UnsupportedContext,
                    .message = "A use is in an argument of `__builtin_constant_p` or an object-size builtin, which "
                               "answers what the compiler can prove about it there; it can prove more about the value "
                               "written out than about the variable.",
                };
            }
        }
        if (parent.get<FunctionDecl>() || parent.get<TranslationUnitDecl>()) {
            return Refusal{
                .code = codes::UnsupportedContext,
                .message = "A use is outside the block of the declaration.",
            };
        }
        node = parent;
    }
}

bool isScalarVariableType(QualType type) {
    return !type->isDependentType() && !type.isVolatileQualified() &&
           (type->isIntegralOrEnumerationType() || type->isFloatingType() || type->isPointerType());
}

const Expr *withoutValueConversions(const Expr *initializer, bool &isConverted) {
    isConverted = false;
    const Expr *current = initializer;
    while (true) {
        if (const auto *parenthesized = dyn_cast<ParenExpr>(current)) {
            current = parenthesized->getSubExpr();
        } else if (const auto *constant = dyn_cast<ConstantExpr>(current)) {
            current = constant->getSubExpr();
        } else if (const auto *cast = dyn_cast<ImplicitCastExpr>(current)) {
            if (cast->getCastKind() != CK_LValueToRValue && cast->getCastKind() != CK_NoOp) {
                isConverted = true;
                return current;
            }
            current = cast->getSubExpr();
        } else {
            return current;
        }
    }
}

// True when nothing can change what a copy of the source variable reads between the declaration and the end of its
// block: it is a local of scalar type that is never aliased, captured, or assigned after the declaration.
bool isUnchangedLocalAfter(ASTContext &context, const VarDecl *source, const Stmt *functionBody,
                           const std::string &file, unsigned declarationEnd, unsigned blockEnd) {
    if (!source->hasLocalStorage() || !isScalarVariableType(source->getType()) ||
        source->getType()->isReferenceType()) {
        return false;
    }
    for (const DeclRefExpr *use : usesOf(source, functionBody)) {
        if (classifyUse(context, use) == UseKind::Other || isInsideLambda(context, use)) {
            return false;
        }
        if (classifyUse(context, use) == UseKind::DirectWrite) {
            auto offset = fileOffsetOfLocation(context, use->getLocation());
            if (!offset || (offset->file == file && offset->offset >= declarationEnd && offset->offset < blockEnd)) {
                return false;
            }
        }
    }
    return true;
}

bool isAtomicExpression(const Expr *expression) {
    expression = expression->IgnoreImplicit();
    if (isa<CXXOperatorCallExpr>(expression)) {
        return false;
    }
    return isa<IntegerLiteral, FloatingLiteral, CharacterLiteral, CXXBoolLiteralExpr, DeclRefExpr, CallExpr, MemberExpr,
               ArraySubscriptExpr, ParenExpr>(expression);
}

// True where the syntax around the use already delimits an expression: a call argument, a return, an initializer, a
// condition or parentheses.
bool surroundingSyntaxDelimits(ASTContext &context, const DeclRefExpr *use, const Expr *initializer) {
    if (const auto *binary = dyn_cast<BinaryOperator>(initializer->IgnoreImplicit()); binary && binary->isCommaOp()) {
        return false;
    }
    DynTypedNode node = DynTypedNode::create(*use);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return false;
        }
        const DynTypedNode parent = parents[0];
        if (parent.get<ImplicitCastExpr>()) {
            node = parent;
            continue;
        }
        if (parent.get<ParenExpr>() || parent.get<ReturnStmt>() || parent.get<IfStmt>() || parent.get<SwitchStmt>()) {
            return true;
        }
        if (const auto *variable = parent.get<VarDecl>()) {
            return !isa<DecompositionDecl>(variable);
        }
        if (const auto *call = parent.get<CallExpr>()) {
            return !isa<CXXOperatorCallExpr>(call) && call->getCallee() != node.get<Stmt>();
        }
        return false;
    }
}

} // namespace

static RefactoringResult inlineVariableAnalyzedInOneTranslationUnit(const Workspace &workspace,
                                                                    const InlineVariableRequest &request) {
    auto refuse = [&](RefusalReason reason) { return RefactoringResult::refused(workspace.root(), std::move(reason)); };
    LoadedWorkspace loaded;
    if (auto refusal = loadWorkspace(workspace, loaded)) {
        return refuse(*refusal);
    }
    const NamedDecl *named = nullptr;
    if (auto refusal = findDeclarationAtCursor(workspace, loaded, request.file, request.at, named)) {
        return refuse(*refusal);
    }
    auto file = workspace.absolutePath(request.file);
    auto textOrError = workspace.read(file);
    if (!textOrError) {
        llvm::consumeError(textOrError.takeError());
        return refuse(makeRefusal(codes::InvalidLocation, "Cannot read " + request.file + "."));
    }
    const std::string text = *textOrError;
    auto problemAt = [&](const char *code, std::string message, unsigned offset = 0, unsigned length = 0) {
        return refuse(makeRefusal(code, std::move(message),
                                  rangeOf(workspace, FileOffset{.file = file, .offset = offset}, length)));
    };
    const bool checked = !request.naive;

    const auto *variable = dyn_cast<VarDecl>(named);
    if (!variable || isa<ParmVarDecl>(variable) || !variable->isLocalVarDeclOrParm()) {
        return refuse(makeRefusal(codes::NoSymbol, "The cursor is not on a local variable or a use of one."));
    }
    TranslationUnitBindings *unit = nullptr;
    for (auto &each : loaded.units) {
        if (&each.unit->getASTContext() == &variable->getASTContext()) {
            unit = &each;
            break;
        }
    }
    if (!unit) {
        return refuse(makeRefusal(codes::NoSymbol, "The cursor is not on a local variable or a use of one."));
    }
    ASTContext &context = unit->unit->getASTContext();

    auto declarationParents = context.getParents(*variable);
    const DeclStmt *declarationStatement = nullptr;
    if (declarationParents.size() == 1) {
        declarationStatement = declarationParents[0].get<DeclStmt>();
    }
    const CompoundStmt *block = nullptr;
    if (declarationStatement) {
        auto statementParents = context.getParents(*declarationStatement);
        if (statementParents.size() == 1) {
            block = statementParents[0].get<CompoundStmt>();
        }
    }
    auto variableRange = fileRangeOf(context, variable->getSourceRange());
    if (!block || !variable->hasLocalStorage() || !variable->isLocalVarDecl()) {
        return refuse(makeRefusal(codes::UnsupportedContext,
                                  "The variable is static, or not declared directly in a block by its own statement."));
    }
    if (!variableRange || variableRange->file != file) {
        return refuse(makeRefusal(codes::MacroInvolved, "The declaration is written with a macro or in another file."));
    }
    auto declarationRange = fileRangeOf(context, declarationStatement->getSourceRange());
    auto blockRange = fileRangeOf(context, block->getSourceRange());
    if (!declarationRange || !blockRange || declarationRange->file != file || blockRange->file != file) {
        return problemAt(codes::MacroInvolved, "The declaration or its block is written with a macro.",
                         variableRange->begin);
    }
    const unsigned declarationBegin = declarationRange->begin;
    const unsigned declarationEnd = declarationRange->end;
    const std::string declarationText = text.substr(declarationBegin, declarationEnd - declarationBegin);
    const std::string blockText = text.substr(blockRange->begin, blockRange->end - blockRange->begin);
    const std::string name = variable->getNameAsString();

    const FunctionDecl *function = enclosingFunctionOf(context, DynTypedNode::create(*declarationStatement));
    if (checked) {
        if (!function || !function->hasBody()) {
            return problemAt(codes::UnsupportedContext, "The variable is not in a function body.", declarationBegin);
        }
        if (isInTemplate(context, DynTypedNode::create(*declarationStatement))) {
            return problemAt(codes::TemplateInvolved, "The variable is in a template.", declarationBegin);
        }
        if (!declarationStatement->isSingleDecl()) {
            return problemAt(codes::UnsupportedContext, "The declaration declares several variables.",
                             declarationBegin);
        }
        if (variable->isConstexpr() || variable->isStaticLocal() || variable->getTLSKind() != VarDecl::TLS_None ||
            variable->hasAttrs() || variable->getType()->isReferenceType() ||
            variable->getType().isVolatileQualified()) {
            return problemAt(
                codes::UnsupportedContext,
                "The variable is constexpr, static, thread-local, volatile, a reference or has attributes.",
                variableRange->begin);
        }
        if (!variable->hasInit()) {
            return problemAt(codes::NotAssignedOnce, "The variable has no initializer.", variableRange->begin);
        }
        if (variable->getInitStyle() != VarDecl::CInit || isa<InitListExpr>(variable->getInit())) {
            return problemAt(codes::TargetTypedExpression,
                             "Only a variable initialized with = and an expression is supported, not parentheses or "
                             "braces.",
                             variableRange->begin);
        }
        if (!isScalarVariableType(variable->getType())) {
            return problemAt(codes::TargetTypedExpression,
                             "Only a number, character, boolean, enumeration or pointer variable is supported.",
                             variableRange->begin);
        }
        if (hasPreprocessorDirective(blockText)) {
            return problemAt(codes::PreprocessorRegion, "The variable's block contains a preprocessor directive.",
                             blockRange->begin);
        }
    }
    if (!variable->hasInit()) {
        return problemAt(codes::NotAssignedOnce, "The variable has no initializer.", variableRange->begin);
    }
    const Expr *initializer = variable->getInit();
    auto initializerRange = fileRangeOf(context, initializer->getSourceRange());
    if (!initializerRange || initializerRange->file != file || initializerRange->begin < declarationBegin ||
        initializerRange->end > declarationEnd) {
        return problemAt(codes::MacroInvolved, "The initializer is written with a macro.", declarationBegin);
    }
    const std::string initializerText =
        text.substr(initializerRange->begin, initializerRange->end - initializerRange->begin);
    bool initializerIsConverted = false;
    const Expr *initializerValue = withoutValueConversions(initializer, initializerIsConverted);

    if (checked) {
        if (initializerIsConverted ||
            !clang::ASTContext::hasSameUnqualifiedType(variable->getType(), initializerValue->getType())) {
            return problemAt(codes::TargetTypedExpression,
                             "The initializer is converted to the variable's type, so the variable's type is not the "
                             "value's own.",
                             initializerRange->begin);
        }
        if (!variable->getType()->isPointerType() &&
            initializerValue->isNullPointerConstant(context, Expr::NPC_NeverValueDependent) != Expr::NPCK_NotNull) {
            return problemAt(codes::TargetTypedExpression, "The value may be a null pointer constant, such as 0.",
                             initializerRange->begin);
        }
        InitializerHazards hazards;
        hazards.TraverseStmt(const_cast<Expr *>(initializer));
        if (hazards.hasLambdaOrStatementExpression) {
            return problemAt(codes::UnsupportedContext, "The initializer contains a lambda or statement expression.",
                             initializerRange->begin);
        }
        if (hazards.bindsTemporary) {
            return problemAt(codes::DestructorTiming,
                             "The initializer creates a temporary with a destructor, which would run at the end of "
                             "another statement.",
                             initializerRange->begin);
        }
        if (hazards.materializesTemporary) {
            return problemAt(codes::TemporaryLifetime,
                             "The initializer binds a reference to a temporary, whose lifetime would change.",
                             initializerRange->begin);
        }
        if (hazards.readsVolatile) {
            return problemAt(codes::ValueNotStable, "The initializer reads a volatile object.",
                             initializerRange->begin);
        }
        if (containsComment(declarationText)) {
            return problemAt(codes::CommentWouldBeLost, "The declaration contains a comment.", declarationBegin);
        }
        if (hasPreprocessorDirective(declarationText)) {
            return problemAt(codes::PreprocessorRegion, "The declaration contains a preprocessor directive.",
                             declarationBegin);
        }
    }
    // The declaration line is deleted, so it has to hold nothing but the declaration.
    auto indentation = indentationIfFirstOnLine(text, declarationBegin);
    if (!indentation) {
        return problemAt(codes::UnsupportedContext, "The declaration shares its line with earlier code.",
                         declarationBegin);
    }
    if (!restOfLineIsBlank(text, declarationEnd)) {
        auto rest = llvm::StringRef(text).substr(declarationEnd, endOfLine(text, declarationEnd) - declarationEnd);
        rest = rest.ltrim(" \t");
        return problemAt(rest.starts_with("//") || rest.starts_with("/*") ? codes::CommentWouldBeLost
                                                                          : codes::UnsupportedContext,
                         "The declaration shares its line with a comment or other code.", declarationEnd);
    }

    std::vector<const DeclRefExpr *> uses = usesOf(variable, block);
    if (uses.empty()) {
        return problemAt(codes::NoSymbol, "The variable is never used.", variableRange->begin);
    }
    std::vector<OffsetRange> useRanges;
    std::set<unsigned> useOffsets;
    for (const DeclRefExpr *use : uses) {
        auto range = fileRangeOf(context, use->getSourceRange());
        if (!range || range->file != file) {
            return problemAt(codes::MacroInvolved, "A use is written with a macro.", variableRange->begin);
        }
        useRanges.push_back(*range);
        useOffsets.insert(range->begin);
    }
    for (auto it = unit->namedAtTokenInMacro.lower_bound(FileOffset{.file = file, .offset = declarationBegin});
         it != unit->namedAtTokenInMacro.end() && it->first.file == file && it->first.offset < blockRange->end; ++it) {
        for (const NamedDecl *candidate : it->second) {
            if (candidate->getCanonicalDecl() == variable->getCanonicalDecl()) {
                return problemAt(codes::MacroInvolved, "A macro in the block names the variable.", it->first.offset);
            }
        }
    }
    if (checked) {
        for (auto it = unit->namedAtToken.lower_bound(FileOffset{.file = file, .offset = declarationEnd});
             it != unit->namedAtToken.end() && it->first.file == file && it->first.offset < blockRange->end; ++it) {
            for (const NamedDecl *candidate : it->second) {
                if (candidate->getCanonicalDecl() == variable->getCanonicalDecl() &&
                    !useOffsets.contains(it->first.offset)) {
                    return problemAt(codes::UnsupportedContext,
                                     "The variable is named where the tool cannot replace it, such as a lambda "
                                     "capture list.",
                                     it->first.offset);
                }
            }
        }
        for (std::size_t index = 0; index < uses.size(); ++index) {
            if (auto problem = contextProblemOfUse(context, uses[index], block)) {
                return problemAt(problem->code, problem->message, useRanges[index].begin);
            }
            if (isFloatingPointMultiplication(initializerValue) && isOperandOfAddition(context, uses[index])) {
                return problemAt(codes::UnsupportedContext,
                                 "The value is a floating-point multiplication and the variable is added or "
                                 "subtracted, which the compiler could then fuse into one operation, rounded once; "
                                 "the variable rounds the product before it is added.",
                                 useRanges[index].begin);
            }
            if (isInConditionThatDecidesAFusion(context, uses[index])) {
                return problemAt(codes::UnsupportedContext,
                                 "A use is in the condition of a conditional expression whose floating-point "
                                 "multiplication the addition or subtraction around it can fuse with, rounded once, "
                                 "when the compiler works out the condition, as it may with the value written out.",
                                 useRanges[index].begin);
            }
            if (const auto *initialized = variableInitializedBy(context, uses[index]);
                initialized && initialized->getType().isConstQualified() && initializerValue->isEvaluatable(context)) {
                return problemAt(codes::UnsupportedContext,
                                 "A use initializes `" + initialized->getNameAsString() +
                                     "`, whose type is const: with the value written out, the compiler could work "
                                     "out its value and use it as a constant, as in an array bound or "
                                     "`__builtin_constant_p`.",
                                 useRanges[index].begin);
            }
            if (classifyUse(context, uses[index]) != UseKind::Read) {
                return problemAt(codes::NotAssignedOnce,
                                 "The variable is assigned, incremented, has its address taken or is bound to a "
                                 "reference.",
                                 useRanges[index].begin);
            }
        }

        const Stmt *functionBody = function->getBody();
        bool isStable = initializerValue->isEvaluatable(context);
        if (!isStable) {
            if (const auto *reference = dyn_cast<DeclRefExpr>(initializerValue)) {
                if (const auto *source = dyn_cast<VarDecl>(reference->getDecl())) {
                    isStable =
                        isUnchangedLocalAfter(context, source, functionBody, file, declarationEnd, blockRange->end);
                }
            }
        }
        if (!isStable) {
            if (uses.size() != 1) {
                return problemAt(codes::ValueNotStable,
                                 "The value is not a constant or an unchanged local, and the variable is used "
                                 "more than once.",
                                 initializerRange->begin);
            }
            const Stmt *nextStatement = nullptr;
            for (const auto *it = block->body_begin(); it != block->body_end(); ++it) {
                if (*it == declarationStatement && std::next(it) != block->body_end()) {
                    nextStatement = *std::next(it);
                }
            }
            auto placement = placementOf(context, uses[0]);
            if (placement.refusal) {
                return problemAt(placement.refusal->code, placement.refusal->message, useRanges[0].begin);
            }
            if (!placement.containing || placement.containing != nextStatement) {
                return problemAt(codes::ValueNotStable,
                                 "The value is not a constant or an unchanged local, and the use is not in the "
                                 "statement right after the declaration.",
                                 useRanges[0].begin);
            }
            IndependenceAnalysis independence(context, function);
            for (const Expr *earlier : placement.evaluatedBefore) {
                if (!independence.areIndependent(earlier, initializer)) {
                    return problemAt(codes::EvaluationOrder,
                                     "Something the statement evaluates before the use may depend on the value, and "
                                     "the tool cannot show they are independent.",
                                     useRanges[0].begin);
                }
            }
        }
    }

    const bool wrapInParentheses = !isAtomicExpression(initializer);
    auto parenthesizedAt = [&](std::size_t index) {
        return wrapInParentheses && !surroundingSyntaxDelimits(context, uses[index], initializer);
    };
    std::string newline = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    unsigned lineStart = startOfLine(text, declarationBegin);
    unsigned lineEnd = endOfLine(text, declarationEnd);
    if (lineEnd < text.size()) {
        ++lineEnd;
    }
    EditMap edits;
    bool added = edits.add(file, Replacement{.offset = lineStart, .length = lineEnd - lineStart, .newText = ""});
    for (std::size_t index = 0; index < uses.size(); ++index) {
        std::string copy = parenthesizedAt(index) ? "(" + initializerText + ")" : initializerText;
        added = edits.add(file,
                          Replacement{
                              .offset = useRanges[index].begin,
                              .length = useRanges[index].end - useRanges[index].begin,
                              .newText = copy,
                          }) &&
                added;
    }
    if (!added) {
        return problemAt(codes::UnsupportedContext, "The edits overlap.", declarationBegin);
    }
    if (!checked) {
        return RefactoringResult::success(workspace.root(), protocolEdits(workspace, edits));
    }
    if (auto compileProblem = verifyCompiles(workspace, edits, "inlining the variable")) {
        return refuse(*compileProblem);
    }
    {
        auto overlay = applyEdits(workspace, edits);
        auto parsedAfter = parse(workspace, overlay);
        auto after = collectBindings(workspace, parsedAfter);
        const DeclIdentity variableIdentity = identityOf(variable);
        const unsigned initializerLength = initializerRange->end - initializerRange->begin;
        std::vector<unsigned> copyStarts;
        copyStarts.reserve(uses.size());
        for (std::size_t index = 0; index < uses.size(); ++index) {
            copyStarts.push_back(edits.mapOffset(file, useRanges[index].begin) + (parenthesizedAt(index) ? 1 : 0));
        }
        BindingExpectations expectations;
        expectations.relocate = [&](const FileOffset &before) -> std::optional<FileOffset> {
            if (before.file == file && initializerRange->begin <= before.offset &&
                before.offset < initializerRange->end) {
                return FileOffset{.file = file, .offset = copyStarts[0] + (before.offset - initializerRange->begin)};
            }
            return std::nullopt;
        };
        expectations.isDropped = [&](const BindingKey &key, const DeclIdentity &identity) {
            bool inDeclarationOutsideInitializer =
                key.location.file == file && declarationBegin <= key.location.offset &&
                key.location.offset < declarationEnd &&
                !(initializerRange->begin <= key.location.offset && key.location.offset < initializerRange->end);
            return identity == variableIdentity || inDeclarationOutsideInitializer;
        };
        expectations.isNew = [&](const BindingKey &key) {
            if (key.location.file != file) {
                return false;
            }
            for (std::size_t index = 1; index < copyStarts.size(); ++index) {
                if (copyStarts[index] <= key.location.offset &&
                    key.location.offset < copyStarts[index] + initializerLength) {
                    return true;
                }
            }
            return false;
        };
        if (auto difference = compareBindings(loaded.units, after, edits, expectations)) {
            return refuse(makeRefusal(
                codes::BindingWouldChange,
                "After inlining the variable, a reference would bind differently: " + difference->description + ".",
                rangeOf(workspace, edits.unmap(difference->location))));
        }
        for (const auto &afterUnit : after) {
            for (std::size_t index = 1; index < copyStarts.size(); ++index) {
                std::size_t firstCount = 0;
                std::size_t copyCount = 0;
                for (const auto &[key, identities] : afterUnit.bindings) {
                    if (key.location.file != file) {
                        continue;
                    }
                    unsigned offset = key.location.offset;
                    if (copyStarts[0] <= offset && offset < copyStarts[0] + initializerLength) {
                        ++firstCount;
                        auto counterpart = afterUnit.bindings.find(BindingKey{
                            .location =
                                FileOffset{
                                    .file = file,
                                    .offset = copyStarts[index] + (offset - copyStarts[0]),
                                },
                            .role = key.role,
                        });
                        if (counterpart == afterUnit.bindings.end() || counterpart->second != identities) {
                            return refuse(makeRefusal(
                                codes::BindingWouldChange,
                                "After inlining the variable, a name in the copied value would bind differently at "
                                "another use.",
                                rangeOf(workspace,
                                        edits.unmap(FileOffset{.file = file, .offset = copyStarts[index]}))));
                        }
                    } else if (copyStarts[index] <= offset && offset < copyStarts[index] + initializerLength) {
                        ++copyCount;
                    }
                }
                if (firstCount != copyCount) {
                    return refuse(makeRefusal(
                        codes::BindingWouldChange,
                        "After inlining the variable, the copied value would bind differently "
                        "at another use.",
                        rangeOf(workspace, edits.unmap(FileOffset{.file = file, .offset = copyStarts[index]}))));
                }
            }
        }
    }
    return RefactoringResult::success(workspace.root(), protocolEdits(workspace, edits));
}

RefactoringResult inlineVariable(const Workspace &workspace, const InlineVariableRequest &request) {
    if (request.naive) {
        return inlineVariableAnalyzedInOneTranslationUnit(workspace, request);
    }
    return sameInEveryTranslationUnit(workspace, request.file, [&](const Workspace &each) {
        return inlineVariableAnalyzedInOneTranslationUnit(each, request);
    });
}

} // namespace riktig
