#include "ReturnFromEachBranch.h"

#include "FunctionRefactoring.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "SharedRules.h"
#include "SourceText.h"
#include "Support.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

struct Candidate {
    const IfStmt *statement = nullptr;
    const ReturnStmt *returnStatement = nullptr;
    const VarDecl *variable = nullptr;
};

// The assignments that end each branch of an if / else if / else chain, or false when a branch ends otherwise.
struct BranchEnds {
    std::vector<const BinaryOperator *> assignments;
    std::string failure;
};

const Stmt *lastStatementOf(const Stmt *branch) {
    if (const auto *block = dyn_cast<CompoundStmt>(branch)) {
        return block->body_empty() ? nullptr : block->body_back();
    }
    return branch;
}

void collectBranchEnds(const IfStmt *statement, const VarDecl *variable, BranchEnds &ends) {
    if (!ends.failure.empty()) {
        return;
    }
    if (statement->isConstexpr() || statement->isConsteval()) {
        ends.failure = "an if constexpr or if consteval statement";
        return;
    }
    if (!statement->getElse()) {
        ends.failure = "an if without else, where the variable keeps its earlier value on the other path";
        return;
    }
    auto addBranch = [&](const Stmt *branch) {
        const auto *last = lastStatementOf(branch);
        const auto *assignment = last ? dyn_cast<BinaryOperator>(last) : nullptr;
        auto *target = assignment ? dyn_cast<DeclRefExpr>(assignment->getLHS()->IgnoreParens()) : nullptr;
        if (!assignment || assignment->getOpcode() != BO_Assign || !target || target->getDecl() != variable ||
            isa<InitListExpr>(assignment->getRHS()->IgnoreParenImpCasts())) {
            ends.failure = "a branch that does not end by assigning the variable with a plain =";
            return;
        }
        ends.assignments.push_back(assignment);
    };
    addBranch(statement->getThen());
    if (const auto *chained = dyn_cast<IfStmt>(statement->getElse())) {
        collectBranchEnds(chained, variable, ends);
    } else {
        addBranch(statement->getElse());
    }
}

struct VariableUses : RecursiveASTVisitor<VariableUses> {
    ASTContext *context = nullptr;
    const VarDecl *variable = nullptr;
    bool plain = true;
    bool VisitDeclRefExpr(DeclRefExpr *reference) {
        if (reference->getDecl() != variable) {
            return true;
        }
        DynTypedNode node = DynTypedNode::create(*static_cast<const Expr *>(reference));
        while (true) {
            auto parents = context->getParents(node);
            if (parents.size() != 1) {
                plain = false;
                return true;
            }
            if (const auto *parent = parents[0].get<ParenExpr>()) {
                node = DynTypedNode::create(*parent);
                continue;
            }
            if (const auto *cast = parents[0].get<ImplicitCastExpr>()) {
                plain = plain && cast->getCastKind() == CK_LValueToRValue;
                return true;
            }
            if (const auto *assignment = parents[0].get<BinaryOperator>()) {
                plain =
                    plain && assignment->getOpcode() == BO_Assign && assignment->getLHS()->IgnoreParens() == reference;
                return true;
            }
            plain = false;
            return true;
        }
    }
    bool VisitLambdaExpr(LambdaExpr *lambda) {
        for (const auto &capture : lambda->captures()) {
            if (capture.capturesVariable() && capture.getCapturedVar() == variable) {
                plain = false;
            }
        }
        return true;
    }
};

struct CandidateFinder : RecursiveASTVisitor<CandidateFinder> {
    ASTContext *context = nullptr;
    std::string file;
    unsigned cursor = 0;
    Candidate found;

    bool covers(const Expr *expression) const {
        auto range = fileRangeOf(*context, expression->getSourceRange());
        return range && range->file == file && range->begin <= cursor && cursor <= range->end;
    }
    bool VisitCompoundStmt(CompoundStmt *block) {
        if (found.statement) {
            return true;
        }
        const Stmt *previous = nullptr;
        for (const Stmt *current : block->body()) {
            const auto *ifStatement = previous ? dyn_cast<IfStmt>(previous) : nullptr;
            const auto *returnStatement = dyn_cast<ReturnStmt>(current);
            const auto *returned = returnStatement && returnStatement->getRetValue()
                                       ? dyn_cast<DeclRefExpr>(returnStatement->getRetValue()->IgnoreParenImpCasts())
                                       : nullptr;
            const auto *variable = returned ? dyn_cast<VarDecl>(returned->getDecl()) : nullptr;
            previous = current;
            if (!ifStatement || !variable) {
                continue;
            }
            bool cursorOnVariable = covers(returned);
            if (!cursorOnVariable) {
                BranchEnds ends;
                collectBranchEnds(ifStatement, variable, ends);
                for (const auto *assignment : ends.assignments) {
                    cursorOnVariable = cursorOnVariable || covers(assignment->getLHS());
                }
            }
            if (cursorOnVariable) {
                found = Candidate{.statement = ifStatement, .returnStatement = returnStatement, .variable = variable};
                return true;
            }
        }
        return true;
    }
};

} // namespace

RefactoringResult returnFromEachBranch(const Workspace &workspace, const ReturnFromEachBranchRequest &request) {
    if (!request.experimental) {
        return RefactoringResult::refused(workspace.root(), experimentalRefusal());
    }
    auto refuse = [&](RefusalReason reason) { return RefactoringResult::refused(workspace.root(), std::move(reason)); };
    LoadedWorkspace loaded;
    if (auto refusal = loadWorkspace(workspace, loaded)) {
        return refuse(*refusal);
    }
    auto file = workspace.absolutePath(request.file);
    auto textOrError = workspace.read(file);
    if (!textOrError) {
        llvm::consumeError(textOrError.takeError());
        return refuse(makeRefusal(codes::InvalidLocation, "Cannot read " + request.file + "."));
    }
    const std::string text = *textOrError;
    auto cursor = offsetOfPosition(text, request.at);
    if (!cursor) {
        return refuse(makeRefusal(codes::InvalidLocation, "The position is not in the file."));
    }
    auto here = [&](unsigned offset, unsigned length = 0) {
        return rangeOf(workspace, FileOffset{.file = file, .offset = offset}, length);
    };

    TranslationUnitBindings *unit = nullptr;
    Candidate candidate;
    for (auto &each : loaded.units) {
        if (each.timesCompiled(file, *cursor) == 0) {
            continue;
        }
        CandidateFinder finder;
        finder.context = &each.unit->getASTContext();
        finder.file = file;
        finder.cursor = *cursor;
        finder.TraverseDecl(finder.context->getTranslationUnitDecl());
        if (finder.found.statement) {
            unit = &each;
            candidate = finder.found;
        }
        break;
    }
    if (!candidate.statement) {
        return refuse(makeRefusal(codes::NotAReturnedVariable,
                                  "The cursor is not on the variable of a `return` that follows an if statement, or on "
                                  "the target of an assignment that ends one of its branches.",
                                  here(*cursor)));
    }
    ASTContext &context = unit->unit->getASTContext();
    auto problem = [&](const char *code, std::string message, SourceRange range = {}) {
        std::optional<FileRange> location = here(*cursor);
        if (range.isValid()) {
            if (auto fileRange = fileRangeOf(context, range)) {
                location = here(fileRange->begin, fileRange->end - fileRange->begin);
            }
        }
        return refuse(makeRefusal(code, std::move(message), location));
    };
    const VarDecl *variable = candidate.variable;
    const std::string name = variable->getNameAsString();
    BranchEnds ends;
    collectBranchEnds(candidate.statement, variable, ends);

    const FunctionDecl *function = enclosingFunctionOf(context, DynTypedNode::create(*candidate.returnStatement));
    if (!request.naive) {
        if (!function || !function->hasBody()) {
            return problem(codes::UnsupportedContext, "The statement is not in a function body.");
        }
        if (isInTemplate(context, DynTypedNode::create(*candidate.returnStatement))) {
            return problem(codes::TemplateInvolved, "The function is a template or a member of one.");
        }
        if (functionAroundHasDirective(context, DynTypedNode::create(*candidate.returnStatement), text)) {
            return problem(codes::PreprocessorRegion, "The function has a preprocessor directive, so the statement may "
                                                      "have other code around it in another configuration.");
        }
        if (isa<CoroutineBodyStmt>(function->getBody())) {
            return problem(codes::ContainsCoroutineKeyword, "The function is a coroutine.");
        }
        if (!ends.failure.empty()) {
            return problem(codes::BranchDoesNotAssign, "The if statement has " + ends.failure + ".",
                           candidate.statement->getSourceRange());
        }
        if (!variable->hasLocalStorage() || variable->isStaticLocal() || variable->getDeclContext() != function ||
            variable->getType()->isReferenceType() || !variable->getType()->isScalarType() ||
            variable->getType().isVolatileQualified()) {
            return problem(codes::NotALocalVariable,
                           "The returned variable must be a scalar local variable (or by-value parameter) of this "
                           "function, not a reference, static, or captured one.",
                           candidate.returnStatement->getSourceRange());
        }
        if (function->getReturnType().getCanonicalType().getUnqualifiedType() !=
            variable->getType().getCanonicalType().getUnqualifiedType()) {
            return problem(codes::ReturnTypeDiffers,
                           "The function's return type is not the variable's type, so returning the value directly "
                           "could convert it differently.",
                           candidate.returnStatement->getSourceRange());
        }
        if (function->getDeclaredReturnType()->getContainedDeducedType()) {
            for (const auto *assignment : ends.assignments) {
                if (assignment->getRHS()->IgnoreParenImpCasts()->getType().getCanonicalType().getUnqualifiedType() !=
                    variable->getType().getCanonicalType().getUnqualifiedType()) {
                    return problem(codes::ReturnTypeDiffers,
                                   "The function's return type is deduced from the variable, and a value assigned to "
                                   "it has another type, which would be the return type instead.",
                                   assignment->getSourceRange());
                }
            }
        }
        VariableUses uses;
        uses.context = &context;
        uses.variable = variable;
        uses.TraverseStmt(const_cast<Stmt *>(function->getBody()));
        if (!uses.plain) {
            return problem(codes::VariableObservable,
                           "The variable is used other than by reading its value or assigning it with =: its address "
                           "may be taken, or a lambda or reference may observe it after the assignment.",
                           candidate.returnStatement->getSourceRange());
        }
    }
    auto returnRange = fileRangeOf(context, candidate.returnStatement->getSourceRange());
    auto afterSemicolon = returnRange ? nextTokenAfter(context, candidate.returnStatement->getEndLoc()) : std::nullopt;
    if (!returnRange || returnRange->file != file) {
        return problem(codes::MacroInvolved, "The return statement is written with a macro.");
    }
    unsigned returnEnd = returnRange->end;
    if (afterSemicolon && afterSemicolon->begin == returnRange->end && text[afterSemicolon->begin] == ';') {
        returnEnd = afterSemicolon->end;
    }
    if (!request.naive &&
        (!indentationIfFirstOnLine(text, returnRange->begin) || !restOfLineHasOnlyComments(text, returnEnd))) {
        return problem(codes::UnsupportedContext, "The return statement must be alone on its line.",
                       candidate.returnStatement->getSourceRange());
    }

    EditMap edits;
    for (const auto *assignment : ends.assignments) {
        auto assignmentRange = fileRangeOf(context, assignment->getSourceRange());
        auto valueRange = fileRangeOf(context, assignment->getRHS()->getSourceRange());
        if (!assignmentRange || !valueRange || assignmentRange->file != file || valueRange->file != file) {
            return problem(codes::MacroInvolved, "An assignment is written with a macro.",
                           assignment->getSourceRange());
        }
        std::string between =
            withCommentsBlanked(text.substr(assignmentRange->begin, valueRange->begin - assignmentRange->begin));
        std::string squeezed;
        for (char character : between) {
            if (!isspace(static_cast<unsigned char>(character)) && character != '(' && character != ')') {
                squeezed += character;
            }
        }
        if (squeezed != name + "=") {
            return problem(codes::UnsupportedContext, "An assignment has unusual syntax before its value.",
                           assignment->getSourceRange());
        }
        // The value's own parentheses are not part of the span before the value.
        edits.add(file, Replacement{
                            .offset = assignmentRange->begin,
                            .length = valueRange->begin - assignmentRange->begin,
                            .newText = "return ",
                        });
    }
    unsigned deleteBegin = startOfLine(text, returnRange->begin);
    unsigned deleteEnd = endOfLine(text, returnEnd);
    if (deleteEnd < text.size()) {
        ++deleteEnd;
    }
    if (request.naive &&
        (!indentationIfFirstOnLine(text, returnRange->begin) || !restOfLineHasOnlyComments(text, returnEnd))) {
        deleteBegin = returnRange->begin;
        deleteEnd = returnEnd;
    }
    edits.add(file, Replacement{.offset = deleteBegin, .length = deleteEnd - deleteBegin, .newText = ""});
    if (auto refusal = verifyCompiles(workspace, edits, "returning from each branch")) {
        return refuse(*refusal);
    }
    return successWith(workspace, edits);
}

} // namespace riktig
