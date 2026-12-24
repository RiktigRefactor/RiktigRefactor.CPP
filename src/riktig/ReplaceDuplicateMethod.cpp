#include "ReplaceDuplicateMethod.h"

#include "FunctionRefactoring.h"
#include "NameChecks.h"
#include "OutsideVisibility.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "SharedRules.h"
#include "SourceText.h"
#include "Support.h"
#include "Verification.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"

#include <map>

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

// Compares two function bodies for being identical after binding: the same syntax, with locals and parameters
// matched consistently, and every other name bound to the same declaration. A construct it does not know is not equal.
class BodyComparer {
  public:
    BodyComparer(ASTContext &context, const FunctionDecl *first, const FunctionDecl *second)
        : context_(context), first_(first), second_(second) {
        for (unsigned index = 0; index < first->getNumParams(); ++index) {
            locals_[first->getParamDecl(index)] = second->getParamDecl(index);
            reverse_[second->getParamDecl(index)] = first->getParamDecl(index);
        }
    }

    bool equal(const Stmt *first, const Stmt *second) {
        if (!first || !second) {
            return first == second;
        }
        if (first->getStmtClass() != second->getStmtClass()) {
            return false;
        }
        if (const auto *expression = dyn_cast<Expr>(first)) {
            if (!clang::ASTContext::hasSameType(expression->getType(), cast<Expr>(second)->getType()) ||
                expression->getValueKind() != cast<Expr>(second)->getValueKind()) {
                return false;
            }
        }
        if (!sameNode(first, second)) {
            return false;
        }
        auto firstChildren = first->children();
        auto secondChildren = second->children();
        auto firstIterator = firstChildren.begin();
        auto secondIterator = secondChildren.begin();
        for (; firstIterator != firstChildren.end() && secondIterator != secondChildren.end();
             ++firstIterator, ++secondIterator) {
            if (!equal(*firstIterator, *secondIterator)) {
                return false;
            }
        }
        return firstIterator == firstChildren.end() && secondIterator == secondChildren.end();
    }

  private:
    bool isLocalOf(const VarDecl *variable, const FunctionDecl *function) const {
        if (!variable->hasLocalStorage() && !variable->isStaticLocal()) {
            return false;
        }
        for (const DeclContext *scope = variable->getDeclContext(); scope; scope = scope->getParent()) {
            if (scope == function) {
                return true;
            }
        }
        return false;
    }

    bool sameDeclaration(const ValueDecl *first, const ValueDecl *second) {
        const auto *firstVariable = dyn_cast<VarDecl>(first);
        const auto *secondVariable = dyn_cast<VarDecl>(second);
        bool firstLocal = firstVariable && isLocalOf(firstVariable, first_);
        bool secondLocal = secondVariable && isLocalOf(secondVariable, second_);
        if (firstLocal || secondLocal) {
            if (!firstLocal || !secondLocal) {
                return false;
            }
            auto found = locals_.find(firstVariable);
            return found != locals_.end() && found->second == secondVariable;
        }
        // The two functions may call themselves; that is the same call once one replaces the other.
        const auto *firstFunction = dyn_cast<FunctionDecl>(first);
        const auto *secondFunction = dyn_cast<FunctionDecl>(second);
        if (firstFunction && secondFunction && firstFunction->getCanonicalDecl() == first_->getCanonicalDecl() &&
            secondFunction->getCanonicalDecl() == second_->getCanonicalDecl()) {
            return true;
        }
        return first->getCanonicalDecl() == second->getCanonicalDecl();
    }

    bool sameNode(const Stmt *first, const Stmt *second) {
        if (const auto *declarationStatement = dyn_cast<DeclStmt>(first)) {
            const auto *other = cast<DeclStmt>(second);
            if (!declarationStatement->isSingleDecl() || !other->isSingleDecl()) {
                return false;
            }
            const auto *firstVariable = dyn_cast<VarDecl>(declarationStatement->getSingleDecl());
            const auto *secondVariable = dyn_cast<VarDecl>(other->getSingleDecl());
            if (!firstVariable || !secondVariable || firstVariable->isStaticLocal() ||
                secondVariable->isStaticLocal() || firstVariable->isConstexpr() != secondVariable->isConstexpr() ||
                !clang::ASTContext::hasSameType(firstVariable->getType(), secondVariable->getType())) {
                return false;
            }
            locals_[firstVariable] = secondVariable;
            return equal(firstVariable->getInit(), secondVariable->getInit());
        }
        if (const auto *reference = dyn_cast<DeclRefExpr>(first)) {
            const auto *other = cast<DeclRefExpr>(second);
            return !reference->hasQualifier() == !other->hasQualifier() &&
                   sameDeclaration(reference->getDecl(), other->getDecl());
        }
        if (const auto *integer = dyn_cast<IntegerLiteral>(first)) {
            return integer->getValue() == cast<IntegerLiteral>(second)->getValue();
        }
        if (const auto *character = dyn_cast<CharacterLiteral>(first)) {
            return character->getValue() == cast<CharacterLiteral>(second)->getValue() &&
                   character->getKind() == cast<CharacterLiteral>(second)->getKind();
        }
        if (const auto *floating = dyn_cast<FloatingLiteral>(first)) {
            return floating->getValue().bitwiseIsEqual(cast<FloatingLiteral>(second)->getValue());
        }
        if (const auto *boolean = dyn_cast<CXXBoolLiteralExpr>(first)) {
            return boolean->getValue() == cast<CXXBoolLiteralExpr>(second)->getValue();
        }
        if (const auto *string = dyn_cast<StringLiteral>(first)) {
            return string->getBytes() == cast<StringLiteral>(second)->getBytes() &&
                   string->getKind() == cast<StringLiteral>(second)->getKind();
        }
        if (const auto *binary = dyn_cast<BinaryOperator>(first)) {
            return binary->getOpcode() == cast<BinaryOperator>(second)->getOpcode();
        }
        if (const auto *unary = dyn_cast<UnaryOperator>(first)) {
            return unary->getOpcode() == cast<UnaryOperator>(second)->getOpcode();
        }
        if (const auto *cast_ = dyn_cast<ImplicitCastExpr>(first)) {
            return cast_->getCastKind() == cast<ImplicitCastExpr>(second)->getCastKind();
        }
        if (const auto *member = dyn_cast<MemberExpr>(first)) {
            const auto *other = cast<MemberExpr>(second);
            return member->isArrow() == other->isArrow() &&
                   member->getMemberDecl()->getCanonicalDecl() == other->getMemberDecl()->getCanonicalDecl();
        }
        if (const auto *loop = dyn_cast<ForStmt>(first)) {
            (void)loop;
            return true;
        }
        if (isa<CompoundStmt, ReturnStmt, IfStmt, WhileStmt, DoStmt, BreakStmt, ContinueStmt, NullStmt, ParenExpr,
                ConditionalOperator, CallExpr, ArraySubscriptExpr, CXXNullPtrLiteralExpr, CStyleCastExpr,
                CXXStaticCastExpr, CompoundAssignOperator>(first)) {
            if (const auto *compound = dyn_cast<CompoundAssignOperator>(first)) {
                return compound->getOpcode() == cast<CompoundAssignOperator>(second)->getOpcode();
            }
            if (const auto *block = dyn_cast<CompoundStmt>(first)) {
                return block->size() == cast<CompoundStmt>(second)->size();
            }
            if (const auto *call = dyn_cast<CallExpr>(first)) {
                return !isa<CXXOperatorCallExpr, CXXMemberCallExpr>(call) &&
                       call->getNumArgs() == cast<CallExpr>(second)->getNumArgs();
            }
            return true;
        }
        return false;
    }

    ASTContext &context_;
    const FunctionDecl *first_;
    const FunctionDecl *second_;
    std::map<const VarDecl *, const VarDecl *> locals_;
    std::map<const VarDecl *, const VarDecl *> reverse_;
};

SourceLocation nameLocationOf(const Expr *expression) {
    if (const auto *reference = dyn_cast<DeclRefExpr>(expression)) {
        return reference->getNameInfo().getLoc();
    }
    if (const auto *member = dyn_cast<MemberExpr>(expression)) {
        return member->getMemberLoc();
    }
    return expression->getExprLoc();
}

bool isInsideFunction(const Reference &reference, const FunctionDecl *function) {
    return reference.enclosingFunction &&
           reference.enclosingFunction->getCanonicalDecl() == function->getCanonicalDecl();
}

struct Hazards : RecursiveASTVisitor<Hazards> {
    bool found = false;
    bool VisitPredefinedExpr(PredefinedExpr * /*unused*/) { return found = true, true; }
    bool VisitLambdaExpr(LambdaExpr * /*unused*/) { return found = true, true; }
    bool VisitSourceLocExpr(SourceLocExpr * /*unused*/) { return found = true, true; }
    bool VisitVarDecl(VarDecl *variable) {
        if (variable->isStaticLocal()) {
            found = true;
        }
        return true;
    }
};

} // namespace

RefactoringResult replaceDuplicateMethod(const Workspace &workspace, const ReplaceDuplicateMethodRequest &request) {
    if (!request.experimental) {
        return RefactoringResult::refused(workspace.root(), experimentalRefusal());
    }
    auto refuse = [&](RefusalReason reason) { return RefactoringResult::refused(workspace.root(), std::move(reason)); };
    LoadedWorkspace loaded;
    if (auto refusal = loadWorkspace(workspace, loaded)) {
        return refuse(*refusal);
    }
    const NamedDecl *keepDeclaration = nullptr;
    const NamedDecl *duplicateDeclaration = nullptr;
    if (auto refusal = findDeclarationAtCursor(workspace, loaded, request.keepFile, request.keepAt, keepDeclaration)) {
        return refuse(*refusal);
    }
    if (auto refusal = findDeclarationAtCursor(workspace, loaded, request.file, request.at, duplicateDeclaration)) {
        return refuse(*refusal);
    }
    auto problem = [&](const char *code, std::string message, const NamedDecl *at = nullptr) {
        std::optional<FileRange> range;
        if (at) {
            if (auto offset = fileOffsetOfLocation(at->getASTContext(), at->getLocation())) {
                range = rangeOf(workspace, *offset);
            }
        }
        return refuse(makeRefusal(code, std::move(message), range));
    };
    const auto *keepAsFunction = dyn_cast<FunctionDecl>(keepDeclaration);
    const auto *duplicateAsFunction = dyn_cast<FunctionDecl>(duplicateDeclaration);
    if (!keepAsFunction || !duplicateAsFunction || !keepAsFunction->getDeclName().isIdentifier() ||
        !duplicateAsFunction->getDeclName().isIdentifier()) {
        return problem(codes::NoSymbol, "Both locations must be on functions named by identifiers.", keepDeclaration);
    }
    const auto *keep = cast<FunctionDecl>(keepAsFunction->getCanonicalDecl());
    const auto *duplicate = cast<FunctionDecl>(duplicateAsFunction->getCanonicalDecl());
    if (keep == duplicate) {
        return problem(codes::InvalidTarget, "The function to keep and the duplicate are the same function.", keep);
    }
    auto definitionOf = [&](const FunctionDecl *function) -> const FunctionDecl * {
        for (const auto *declaration : declarationsOf(loaded, function)) {
            if (const auto *candidate = dyn_cast<FunctionDecl>(declaration);
                candidate && candidate->doesThisDeclarationHaveABody()) {
                return candidate;
            }
        }
        return nullptr;
    };
    const FunctionDecl *keepDefinition = definitionOf(keep);
    const FunctionDecl *duplicateDefinition = definitionOf(duplicate);
    if (!keepDefinition || !duplicateDefinition) {
        return problem(codes::DeclaredOutsideWorkspace, "Both functions must be defined in the workspace.", keep);
    }
    ASTContext &context = keepDefinition->getASTContext();
    auto duplicateName = duplicate->getNameAsString();
    auto keepName = keep->getNameAsString();
    auto declarations = declarationsOf(loaded, duplicate);
    auto references = findReferences(workspace, loaded, duplicate);

    if (!request.naive) {
        for (const FunctionDecl *function : {keep, duplicate}) {
            auto identity = identityOf(function);
            if (!workspace.contains(identity.location.file) || identity.tag.find('@') != std::string::npos) {
                return problem(codes::DeclaredOutsideWorkspace,
                               "A function is declared outside the workspace or by a macro.", function);
            }
            if (isa<CXXMethodDecl>(function) || function->isMain() || function->isExternC() || function->isVariadic() ||
                function->isDeleted() || function->isDefaulted() || function->isOverloadedOperator() ||
                function->getTemplatedKind() != FunctionDecl::TK_NonTemplate) {
                return problem(
                    codes::UnsupportedMethod,
                    "Only free functions that are not templates, `main`, variadic or extern \"C\" are supported.",
                    function);
            }
            if (function->isInlineSpecified() != keep->isInlineSpecified() ||
                function->isConstexpr() != keep->isConstexpr() ||
                function->getStorageClass() != keep->getStorageClass() || function->hasAttrs()) {
                return problem(codes::SignatureDiffers, "The functions differ in a specifier or have attributes.",
                               function);
            }
            for (const auto *parameter : function->parameters()) {
                if (parameter->hasDefaultArg()) {
                    return problem(codes::UnsupportedDefault, "A parameter has a default argument.", function);
                }
            }
        }
        if (!clang::ASTContext::hasSameType(keep->getType(), duplicate->getType())) {
            return problem(codes::SignatureDiffers,
                           "The signatures differ (return type, parameter types or exception specification).",
                           duplicate);
        }
        if (keep->getDeclContext()->getRedeclContext() != duplicate->getDeclContext()->getRedeclContext()) {
            return problem(codes::UnsupportedTarget, "The two functions must be in the same namespace.", duplicate);
        }
        Hazards firstHazards;
        firstHazards.TraverseStmt(const_cast<Stmt *>(keepDefinition->getBody()));
        Hazards secondHazards;
        secondHazards.TraverseStmt(const_cast<Stmt *>(duplicateDefinition->getBody()));
        if (firstHazards.found || secondHazards.found) {
            return problem(codes::FunctionNameObserved,
                           "A body uses a function-local static, a lambda, `__func__` or a source location.",
                           duplicate);
        }
        BodyComparer comparer(context, keepDefinition, duplicateDefinition);
        if (!comparer.equal(keepDefinition->getBody(), duplicateDefinition->getBody())) {
            return problem(codes::NotEquivalent,
                           "The bodies are not identical after binding (or use a construct the tool cannot compare).",
                           duplicate);
        }
        if (auto refusal = checkEveryMentionIsUnderstood(workspace, loaded.units, {duplicateName}, {})) {
            return refuse(*refusal);
        }
        if (auto refusal = checkNoLinkerTextNames(workspace, loaded.units, {duplicateName})) {
            return refuse(*refusal);
        }
        if (auto refusal = checkFunctionCanChange(workspace, loaded.units, {duplicate, duplicateDefinition})) {
            return refuse(*refusal);
        }
        if (auto keepFile = fileOffsetOfLocation(keepDefinition->getASTContext(), keepDefinition->getLocation())) {
            auto keepText = workspace.read(keepFile->file);
            if (!keepText) {
                llvm::consumeError(keepText.takeError());
            } else if (functionAroundHasDirective(keepDefinition->getASTContext(),
                                                  DynTypedNode::create(*keepDefinition->getBody()), *keepText)) {
                return problem(codes::PreprocessorRegion,
                               "The function to keep has a preprocessor directive, so it may differ from the duplicate "
                               "in another configuration.",
                               keepDefinition);
            }
        }
        for (const auto &reference : references) {
            if (isInsideFunction(reference, duplicate)) {
                continue;
            }
            auto *referenceContext = reference.context;
            auto at = reference.expression->getExprLoc();
            auto referenceRange = [&]() -> std::optional<FileRange> {
                if (auto offset = fileOffsetOfLocation(*referenceContext, at)) {
                    return rangeOf(workspace, *offset);
                }
                return std::nullopt;
            };
            if (!reference.inWorkspace) {
                return refuse(makeRefusal(codes::ReferenceOutsideWorkspace,
                                          "Code outside the workspace refers to `" + duplicateName + "`.",
                                          referenceRange()));
            }
            if (reference.inMacro) {
                return refuse(
                    makeRefusal(codes::MacroInvolved, "A macro refers to `" + duplicateName + "`.", referenceRange()));
            }
            if (reference.inTemplateInstantiation) {
                return refuse(makeRefusal(codes::TemplateInvolved, "A template refers to `" + duplicateName + "`.",
                                          referenceRange()));
            }
            if (!reference.call) {
                return refuse(makeRefusal(codes::MemberFunctionPointer,
                                          "`" + duplicateName +
                                              "` is used other than by calling it, so its address could be compared.",
                                          referenceRange()));
            }
        }
    }

    // Retarget the calls, then delete every declaration of the duplicate.
    EditMap edits;
    std::vector<std::pair<std::string, OffsetRange>> removed;
    for (const auto &reference : references) {
        if (isInsideFunction(reference, duplicate)) {
            continue;
        }
        auto at = nameLocationOf(reference.expression);
        auto offset = fileOffsetOfLocation(*reference.context, at);
        auto end = endOfTokenAt(*reference.context, at);
        if (!offset || !end) {
            return problem(codes::MacroInvolved, "A reference is written with a macro.", duplicate);
        }
        edits.add(offset->file,
                  Replacement{.offset = offset->offset, .length = *end - offset->offset, .newText = keepName});
    }
    for (const auto *declaration : declarations) {
        const auto *function = cast<FunctionDecl>(declaration);
        auto range = fileRangeOf(function->getASTContext(), function->getSourceRange());
        if (!range) {
            return problem(codes::MacroInvolved, "A declaration of the duplicate is written with a macro.", duplicate);
        }
        auto fileText = workspace.read(range->file);
        if (!fileText) {
            llvm::consumeError(fileText.takeError());
            return problem(codes::InvalidLocation, "Cannot read " + range->file + ".");
        }
        unsigned begin = range->begin;
        unsigned end = range->end;
        if (!function->doesThisDeclarationHaveABody()) {
            auto next = nextTokenAfter(function->getASTContext(), function->getEndLoc());
            if (next && next->begin == end && (*fileText)[next->begin] == ';') {
                end = next->end;
            }
        }
        if (!request.naive) {
            if (!indentationIfFirstOnLine(*fileText, begin) || !restOfLineHasOnlyComments(*fileText, end)) {
                return problem(codes::UnsupportedContext,
                               "A declaration of the duplicate shares its line with other code.", duplicate);
            }
        }
        // Comments right above it describe it, and would then seem to describe the next declaration.
        unsigned deleteBegin = startOfCommentsAbove(*fileText, startOfLine(*fileText, begin));
        unsigned deleteEnd = endOfLine(*fileText, end);
        if (deleteEnd < fileText->size()) {
            ++deleteEnd;
        }
        // Take one blank line along with a definition, so the neighbors keep their spacing.
        if (deleteEnd < fileText->size() && (*fileText)[deleteEnd] == '\n' && deleteBegin > 0 &&
            (*fileText)[deleteBegin - 1] == '\n') {
            ++deleteEnd;
        } else if (deleteEnd < fileText->size() && (*fileText)[deleteEnd] == '\r') {
            // keep CRLF files tidy: leave as is
        }
        if (!edits.add(range->file,
                       Replacement{.offset = deleteBegin, .length = deleteEnd - deleteBegin, .newText = ""})) {
            return problem(codes::UnsupportedContext, "The edits overlap.", duplicate);
        }
        removed.emplace_back(range->file, OffsetRange{.file = range->file, .begin = deleteBegin, .end = deleteEnd});
    }

    if (auto refusal = verifyCompiles(workspace, edits, "replacing the duplicate")) {
        return refuse(*refusal);
    }
    {
        auto overlay = applyEdits(workspace, edits);
        auto parsedAfter = parse(workspace, overlay);
        auto after = collectBindings(workspace, parsedAfter);
        auto duplicateIdentity = identityOf(duplicate);
        auto keepIdentity = identityOf(keep);
        BindingExpectations expectations;
        expectations.isDropped = [&](const BindingKey &key, const DeclIdentity &) {
            for (const auto &[file, span] : removed) {
                if (key.location.file == file && span.begin <= key.location.offset && key.location.offset < span.end) {
                    return true;
                }
            }
            return false;
        };
        expectations.substitute = [&](const BindingKey &, const DeclIdentity &identity) -> std::optional<DeclIdentity> {
            if (identity == duplicateIdentity) {
                return moved(edits, keepIdentity);
            }
            return std::nullopt;
        };
        if (auto difference = compareBindings(loaded.units, after, edits, expectations)) {
            return refuse(makeRefusal(
                codes::BindingWouldChange,
                "After replacing the duplicate, a name would bind differently: " + difference->description + ".",
                rangeOf(workspace, edits.unmap(difference->location))));
        }
    }
    auto result = successWith(workspace, edits);
    std::vector<const NamedDecl *> deleted;
    for (const auto *declaration : declarationsOf(loaded, duplicate)) {
        deleted.push_back(declaration);
    }
    llvm::append_range(result.warnings,
                       warningsForOutsideUsers(workspace, loaded.units, deleted, "would no longer find it"));
    return result;
}

} // namespace riktig
