#include "ConstantEvaluation.h"

#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"
#include "clang/Basic/DiagnosticAST.h"
#include "clang/Basic/PartialDiagnostic.h"
#include "clang/Basic/SourceManager.h"

#include <map>
#include <set>

namespace riktig {

using namespace clang;

namespace {

bool isMutableGlobalVariable(const ValueDecl *declaration) {
    const auto *variable = dyn_cast<VarDecl>(declaration);
    return variable && variable->hasGlobalStorage() && !variable->isConstexpr() &&
           !variable->getType()->isReferenceType() && !variable->getType().isConstQualified();
}

bool isMutableGlobalScalar(const Expr *expression) {
    const auto *reference = dyn_cast<DeclRefExpr>(expression->IgnoreParens());
    return reference && isMutableGlobalVariable(reference->getDecl()) && reference->getType()->isScalarType();
}

// Library functions that compilers know as builtins and never evaluate, unlike `strlen` or `sqrt`.
bool isBuiltinThatIsNeverEvaluated(const FunctionDecl *function) {
    static const std::set<llvm::StringRef> names{
        "printf", "fprintf", "vprintf", "vfprintf", "puts",    "putchar", "fputs", "fputc", "fwrite",
        "scanf",  "fscanf",  "malloc",  "calloc",   "realloc", "free",    "abort", "exit",  "_exit",
    };
    return function->getBuiltinID() && function->getIdentifier() && names.contains(function->getName());
}

// Finds what stops every constant evaluation of code, on every path through it.
// Code that it does not know is taken not to stop one.
class ObstacleFinder {
  public:
    // Asking which obstacles a compiler might see takes a constant condition as known, and counts what only some
    // compilers and language versions evaluate.
    ObstacleFinder(const ASTContext &context, Surroundings surroundings, bool anyThatACompilerMightSee)
        : context_(context), surroundings_(surroundings), anyThatACompilerMightSee_(anyThatACompilerMightSee) {}

    [[nodiscard]] bool alwaysReachedInOrder(llvm::ArrayRef<const Stmt *> statements) const {
        for (const auto *statement : statements) {
            if (alwaysReachedIn(statement)) {
                return true;
            }
            if (mayLeave(statement)) {
                return false;
            }
        }
        return false;
    }

  private:
    [[nodiscard]] bool alwaysReachedIn(const Stmt *statement) const {
        if (!statement) {
            return false;
        }
        if (const auto *expression = dyn_cast<Expr>(statement)) {
            return alwaysReachedInExpression(expression);
        }
        if (const auto *block = dyn_cast<CompoundStmt>(statement)) {
            return alwaysReachedInOrder({block->body_begin(), block->body_end()});
        }
        if (const auto *declaration = dyn_cast<DeclStmt>(statement)) {
            return llvm::any_of(declaration->decls(), [&](const Decl *declared) {
                const auto *variable = dyn_cast<VarDecl>(declared);
                return variable && variable->hasLocalStorage() && alwaysReachedIn(variable->getInit());
            });
        }
        if (const auto *returned = dyn_cast<ReturnStmt>(statement)) {
            return alwaysReachedIn(returned->getRetValue());
        }
        if (const auto *branch = dyn_cast<IfStmt>(statement)) {
            if (alwaysReachedIn(branch->getInit()) || alwaysReachedIn(branch->getConditionVariableDeclStmt()) ||
                (!branch->isConsteval() && alwaysReachedIn(branch->getCond()))) {
                return true;
            }
            bool inThen = alwaysReachedIn(branch->getThen());
            bool inElse = alwaysReachedIn(branch->getElse());
            return (inThen && inElse) ||
                   ((inThen || inElse) && !branch->isConsteval() && mayBeSeenAsKnown(branch->getCond()));
        }
        if (const auto *choice = dyn_cast<SwitchStmt>(statement)) {
            return alwaysReachedIn(choice->getInit()) || alwaysReachedIn(choice->getConditionVariableDeclStmt()) ||
                   alwaysReachedIn(choice->getCond());
        }
        if (const auto *loop = dyn_cast<ForStmt>(statement)) {
            return alwaysReachedIn(loop->getInit()) || alwaysReachedIn(loop->getConditionVariableDeclStmt()) ||
                   alwaysReachedIn(loop->getCond()) ||
                   ((!loop->getCond() || mayBeSeenAsKnown(loop->getCond())) && alwaysReachedIn(loop->getBody()));
        }
        if (const auto *loop = dyn_cast<WhileStmt>(statement)) {
            return alwaysReachedIn(loop->getConditionVariableDeclStmt()) || alwaysReachedIn(loop->getCond()) ||
                   (mayBeSeenAsKnown(loop->getCond()) && alwaysReachedIn(loop->getBody()));
        }
        if (const auto *loop = dyn_cast<DoStmt>(statement)) {
            return alwaysReachedIn(loop->getBody()) || (!mayLeave(loop->getBody()) && alwaysReachedIn(loop->getCond()));
        }
        if (const auto *loop = dyn_cast<CXXForRangeStmt>(statement)) {
            return alwaysReachedIn(loop->getInit()) || alwaysReachedIn(loop->getRangeStmt());
        }
        if (const auto *attributed = dyn_cast<AttributedStmt>(statement)) {
            return alwaysReachedIn(attributed->getSubStmt());
        }
        if (const auto *attempt = dyn_cast<CXXTryStmt>(statement)) {
            return alwaysReachedIn(attempt->getTryBlock());
        }
        return false;
    }

    [[nodiscard]] bool alwaysReachedInExpression(const Expr *expression) const {
        if (isObstacle(expression)) {
            return true;
        }
        if (const auto *choice = dyn_cast<ConditionalOperator>(expression)) {
            bool inTrue = alwaysReachedIn(choice->getTrueExpr());
            bool inFalse = alwaysReachedIn(choice->getFalseExpr());
            return alwaysReachedIn(choice->getCond()) || (inTrue && inFalse) ||
                   ((inTrue || inFalse) && mayBeSeenAsKnown(choice->getCond()));
        }
        if (const auto *operation = dyn_cast<BinaryOperator>(expression); operation && operation->isLogicalOp()) {
            return alwaysReachedIn(operation->getLHS()) ||
                   (mayBeSeenAsKnown(operation->getLHS()) && alwaysReachedIn(operation->getRHS()));
        }
        if (const auto *argument = dyn_cast<CXXDefaultArgExpr>(expression)) {
            return alwaysReachedIn(argument->getExpr());
        }
        if (const auto *rewritten = dyn_cast<CXXRewrittenBinaryOperator>(expression)) {
            return alwaysReachedIn(rewritten->getSemanticForm());
        }
        if (const auto *call = dyn_cast<CallExpr>(expression)) {
            const auto *callee = call->getDirectCallee();
            // The arguments of a builtin, such as __builtin_constant_p, may not be evaluated.
            if (callee && callee->getBuiltinID() && !callee->isInStdNamespace()) {
                return false;
            }
        } else if (!isa<ParenExpr, CastExpr, BinaryOperator, UnaryOperator, CXXConstructExpr, MemberExpr,
                        ArraySubscriptExpr, MaterializeTemporaryExpr, CXXBindTemporaryExpr, ExprWithCleanups,
                        InitListExpr, CXXStdInitializerListExpr>(expression)) {
            return false;
        }
        return llvm::any_of(expression->children(), [&](const Stmt *child) { return alwaysReachedIn(child); });
    }

    [[nodiscard]] bool isObstacle(const Expr *expression) const {
        const auto &options = context_.getLangOpts();
        if (anyThatACompilerMightSee_ && isEvaluatedOnlyAsAnExtension(expression)) {
            return true;
        }
        if (isa<CXXThrowExpr>(expression)) {
            return !options.CPlusPlus26;
        }
        if (const auto *call = dyn_cast<CallExpr>(expression)) {
            const auto *callee = call->getDirectCallee();
            return callee && canNotBeEvaluated(callee);
        }
        if (const auto *construction = dyn_cast<CXXConstructExpr>(expression)) {
            return canNotBeEvaluated(construction->getConstructor());
        }
        // Not even the initializer of a scalar variable can read the variable, so no evaluation can.
        if (const auto *cast = dyn_cast<CastExpr>(expression)) {
            return cast->getCastKind() == CK_LValueToRValue && isMutableGlobalScalar(cast->getSubExpr());
        }
        if (const auto *operation = dyn_cast<UnaryOperator>(expression)) {
            return operation->isIncrementDecrementOp() && isMutableGlobalScalar(operation->getSubExpr());
        }
        if (const auto *operation = dyn_cast<CompoundAssignOperator>(expression)) {
            return isMutableGlobalScalar(operation->getLHS());
        }
        if (const auto *operation = dyn_cast<BinaryOperator>(expression)) {
            return surroundings_ == Surroundings::Lambda && operation->isAssignmentOp() &&
                   isMutableGlobalScalar(operation->getLHS());
        }
        return false;
    }

    [[nodiscard]] bool isEvaluatedOnlyAsAnExtension(const Expr *expression) const {
        if (isa<CXXReinterpretCastExpr>(expression)) {
            return true;
        }
        if (isa<CXXNewExpr, CXXDeleteExpr, CXXDynamicCastExpr, CXXTypeidExpr>(expression)) {
            return !context_.getLangOpts().CPlusPlus20;
        }
        const auto *cast = dyn_cast<CastExpr>(expression);
        if (!cast) {
            return false;
        }
        if (cast->getCastKind() == CK_IntegralToPointer || cast->getCastKind() == CK_PointerToIntegral ||
            (cast->getCastKind() == CK_BitCast && isa<ExplicitCastExpr>(cast))) {
            return true;
        }
        if (cast->getCastKind() != CK_LValueToRValue) {
            return false;
        }
        const auto *reference = dyn_cast<DeclRefExpr>(cast->getSubExpr()->IgnoreParens());
        const auto *variable = reference ? dyn_cast<VarDecl>(reference->getDecl()) : nullptr;
        return cast->getSubExpr()->getType().isVolatileQualified() ||
               (variable && variable->hasGlobalStorage() && !variable->isUsableInConstantExpressions(context_));
    }

    [[nodiscard]] bool canNotBeEvaluated(const FunctionDecl *callee) const {
        if (surroundings_ == Surroundings::Lambda && isBuiltinThatIsNeverEvaluated(callee)) {
            return true;
        }
        if (callee->isConstexpr() || callee->isTrivial() || callee->getBuiltinID()) {
            return false;
        }
        if (callee->isReplaceableGlobalAllocationFunction()) {
            return anyThatACompilerMightSee_;
        }
        // Since C++20, a call of a virtual function can reach a constexpr override of it.
        const auto *method = dyn_cast<CXXMethodDecl>(callee);
        return !method || !method->isVirtual() || !context_.getLangOpts().CPlusPlus20;
    }

    [[nodiscard]] bool mayBeSeenAsKnown(const Expr *condition) const {
        if (!anyThatACompilerMightSee_ || !condition) {
            return false;
        }
        bool value = false;
        return !condition->isValueDependent() && !asksWhetherItIsConstantEvaluated(condition) &&
               condition->EvaluateAsBooleanCondition(value, context_);
    }

    static bool asksWhetherItIsConstantEvaluated(const Expr *condition) {
        struct Finder : RecursiveASTVisitor<Finder> {
            bool found = false;
            bool VisitCallExpr(CallExpr *call) {
                const auto *callee = call->getDirectCallee();
                const auto *name = callee ? callee->getIdentifier() : nullptr;
                found |=
                    name && (name->isStr("is_constant_evaluated") || name->isStr("__builtin_is_constant_evaluated"));
                return true;
            }
        } finder;
        finder.TraverseStmt(const_cast<Expr *>(condition));
        return finder.found;
    }

    static bool mayLeave(const Stmt *statement) {
        struct Finder : RecursiveASTVisitor<Finder> {
            bool found = false;
            bool TraverseLambdaExpr(LambdaExpr * /*unused*/) { return true; }
            bool VisitStmt(Stmt *statement) {
                found |= isa<ReturnStmt, BreakStmt, ContinueStmt, GotoStmt, IndirectGotoStmt, CXXThrowExpr>(statement);
                return true;
            }
        } finder;
        finder.TraverseStmt(const_cast<Stmt *>(statement));
        return finder.found;
    }

    const ASTContext &context_;
    Surroundings surroundings_;
    bool anyThatACompilerMightSee_;
};

// Whether creating an object of the type, without arguments, can't run code of the workspace.
bool isCreatedWithoutTheWorkspace(const Workspace &workspace, QualType type) {
    type = type->getBaseElementTypeUnsafe()->getCanonicalTypeInternal();
    if (type->isPointerType() || type->isReferenceType()) {
        return true;
    }
    const auto *record = type->getAsCXXRecordDecl();
    if (!record) {
        return type->isScalarType();
    }
    if (!record->hasDefinition()) {
        return false;
    }
    if (record->hasTrivialDefaultConstructor()) {
        return true;
    }
    const auto &sourceManager = record->getASTContext().getSourceManager();
    auto location = fileOffsetOf(sourceManager, sourceManager.getExpansionLoc(record->getLocation()));
    if (!location || workspace.contains(location->file)) {
        return false;
    }
    if (const auto *specialization = dyn_cast<ClassTemplateSpecializationDecl>(record)) {
        for (const auto &argument : specialization->getTemplateArgs().asArray()) {
            if (argument.getKind() == TemplateArgument::Type
                    ? !isCreatedWithoutTheWorkspace(workspace, argument.getAsType())
                    : argument.getKind() != TemplateArgument::Integral) {
                return false;
            }
        }
    }
    return true;
}

// The initializer of a class object can use the object while it is still being created, also at compile time.
bool isNeverUsedByItsOwnInitializer(const Workspace &workspace, const VarDecl *variable) {
    if (variable->getType()->isScalarType()) {
        return true;
    }
    const auto *definition = variable->getDefinition();
    if (!definition) {
        return false;
    }
    const auto *initializer = definition->getInit();
    const auto *construction = initializer ? dyn_cast<CXXConstructExpr>(initializer->IgnoreImplicit()) : nullptr;
    bool withoutArguments = !initializer || (construction && llvm::all_of(construction->arguments(), [](const Expr *a) {
                                                 return isa<CXXDefaultArgExpr>(a);
                                             }));
    return withoutArguments && isCreatedWithoutTheWorkspace(workspace, definition->getType());
}

} // namespace

ConstantEvaluation constantEvaluationOf(const ASTContext &context, llvm::ArrayRef<const Stmt *> code,
                                        Surroundings surroundings) {
    if (ObstacleFinder(context, surroundings, false).alwaysReachedInOrder(code)) {
        return ConstantEvaluation::Impossible;
    }
    return ObstacleFinder(context, surroundings, true).alwaysReachedInOrder(code)
               ? ConstantEvaluation::PossibleButCompilersMayDisagree
               : ConstantEvaluation::Possible;
}

bool alwaysUsesAMutableGlobalVariable(const Workspace &workspace, const FunctionDecl *function) {
    llvm::SmallVector<PartialDiagnosticAt, 4> notes;
    if (!function->isConstexpr() || Expr::isPotentialConstantExpr(function, notes)) {
        return false;
    }
    struct Finder : RecursiveASTVisitor<Finder> {
        std::set<const VarDecl *> variables;
        bool VisitDeclRefExpr(DeclRefExpr *reference) {
            if (isMutableGlobalVariable(reference->getDecl())) {
                variables.insert(cast<VarDecl>(reference->getDecl()));
            }
            return true;
        }
    } finder;
    finder.TraverseStmt(function->getBody());
    if (!llvm::all_of(finder.variables,
                      [&](const VarDecl *variable) { return isNeverUsedByItsOwnInitializer(workspace, variable); })) {
        return false;
    }
    return llvm::any_of(notes, [&](const PartialDiagnosticAt &note) {
        auto id = note.second.getDiagID();
        if (id == diag::note_constexpr_modify_global || id == diag::note_constexpr_ltor_non_const_int) {
            return !finder.variables.empty();
        }
        if (id != diag::note_constexpr_ltor_non_constexpr) {
            return false;
        }
        // The note is also written for a constant that is not constexpr, whose value compilers may use.
        llvm::SmallString<128> text;
        note.second.EmitToString(function->getASTContext().getDiagnostics(), text);
        return llvm::any_of(finder.variables, [&](const VarDecl *variable) {
            return text.str().contains("'" + variable->getNameAsString() + "'");
        });
    });
}

std::optional<std::string>
variableThatLostItsConstantInitialization(const std::vector<TranslationUnitBindings> &before,
                                          const std::vector<TranslationUnitBindings> &after) {
    auto constantsIn = [](const TranslationUnitBindings &unit) {
        std::map<std::string, int> constants;
        for (const auto *declaration : unit.declarations) {
            const auto *variable = dyn_cast<VarDecl>(declaration);
            if (!variable || !variable->hasGlobalStorage() || !variable->getInit() ||
                variable->getType()->isDependentType() || variable->getInit()->isValueDependent() ||
                variable->isInvalidDecl()) {
                continue;
            }
            auto location = fileOffsetOf(unit.unit->getSourceManager(),
                                         unit.unit->getSourceManager().getExpansionLoc(variable->getLocation()));
            if (location && unit.workspaceFiles.contains(location->file) &&
                (variable->hasConstantInitialization() || variable->evaluateValue())) {
                ++constants[variable->getQualifiedNameAsString()];
            }
        }
        return constants;
    };
    for (const auto &unitBefore : before) {
        for (const auto &unitAfter : after) {
            if (unitBefore.mainFile != unitAfter.mainFile) {
                continue;
            }
            auto constantsAfter = constantsIn(unitAfter);
            for (const auto &[name, count] : constantsIn(unitBefore)) {
                if (constantsAfter[name] < count) {
                    return name;
                }
            }
        }
    }
    return std::nullopt;
}

} // namespace riktig
