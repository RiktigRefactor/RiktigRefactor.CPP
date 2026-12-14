#include "IntroduceGuardClause.h"

#include "FunctionRefactoring.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "SourceText.h"
#include "Support.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"

#include <cctype>

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

// Where an if statement and its braces are written; every offset is in the file of the if statement.
struct IfLayout {
    unsigned ifKeyword = 0;
    unsigned openParenthesis = 0;
    unsigned closeParenthesis = 0;
    unsigned openBrace = 0;
    unsigned closeBrace = 0;
    unsigned enclosingCloseBrace = 0;
    unsigned conditionBegin = 0;
    unsigned conditionEnd = 0;
    bool braceOnItsOwnLine = false;
};

struct Refused {
    const char *code;
    std::string message;
    std::optional<FileRange> location;
};

class GuardClauseIntroducer {
  public:
    GuardClauseIntroducer(const Workspace &workspace, LoadedWorkspace &loaded, TranslationUnitBindings &unit,
                          const IfStmt *statement, const std::string &file, const std::string &text, bool naive)
        : workspace_(workspace), loaded_(loaded), unit_(unit), context_(unit.unit->getASTContext()),
          statement_(statement), file_(file), text_(text), naive_(naive) {}

    RefactoringResult run() {
        try {
            return introduce();
        } catch (const Refused &refused) {
            return RefactoringResult::refused(workspace_.root(),
                                              makeRefusal(refused.code, refused.message, refused.location));
        }
    }

  private:
    const Workspace &workspace_;
    LoadedWorkspace &loaded_;
    TranslationUnitBindings &unit_;
    ASTContext &context_;
    const IfStmt *statement_;
    const std::string &file_;
    const std::string &text_;
    bool naive_;

    [[noreturn]] void refuse(const char *code, std::string message) const {
        std::optional<FileRange> location;
        if (auto begin = fileOffsetOfLocation(context_, statement_->getIfLoc())) {
            location = rangeOf(workspace_, *begin);
        }
        throw Refused{.code = code, .message = std::move(message), .location = location};
    }

    unsigned offsetOf(SourceLocation location, const char *what) const {
        auto offset = fileOffsetOfLocation(context_, location);
        if (!offset || offset->file != file_) {
            refuse(codes::MacroInvolved, std::string("The ") + what + " is written with a macro.");
        }
        return offset->offset;
    }

    DynTypedNode node(const Stmt *statement) const { return DynTypedNode::create(*statement); }

    const Stmt *onlyParentOf(const DynTypedNode &child, const char *what) const {
        auto parents = context_.getParents(child);
        if (parents.size() != 1) {
            refuse(codes::NoGuardForm, std::string("The ") + what + " has no single enclosing statement.");
        }
        return parents[0].get<Stmt>();
    }

    // The statement that the guard leaves: a function body (return) or a loop body (continue).
    struct Exit {
        const FunctionDecl *function = nullptr;
        bool continuesLoop = false;
        const CompoundStmt *enclosingBlock = nullptr;
    };

    [[nodiscard]] Exit findExit() const {
        Exit exit;
        auto parents = context_.getParents(*statement_);
        exit.enclosingBlock = parents.size() == 1 ? parents[0].get<CompoundStmt>() : nullptr;
        if (naive_ && exit.enclosingBlock) {
            exit.function = enclosingFunctionOf(context_, node(statement_));
            return exit;
        }
        if (!exit.enclosingBlock || exit.enclosingBlock->body_back() != statement_) {
            refuse(codes::NoGuardForm,
                   "The if statement must be directly in a block and be the last statement of that block.");
        }
        auto blockParents = context_.getParents(*exit.enclosingBlock);
        if (blockParents.size() != 1) {
            refuse(codes::NoGuardForm, "The block has no single parent.");
        }
        const DynTypedNode &owner = blockParents[0];
        if (const auto *function = owner.get<FunctionDecl>()) {
            exit.function = function;
        } else if (owner.get<ForStmt>() || owner.get<WhileStmt>() || owner.get<DoStmt>() ||
                   owner.get<CXXForRangeStmt>()) {
            exit.continuesLoop = true;
            exit.function = enclosingFunctionOf(context_, node(statement_));
        } else if (owner.get<LambdaExpr>()) {
            refuse(codes::UnsupportedContext, "The statement is in a lambda.");
        } else {
            refuse(codes::NoGuardForm,
                   "The block must be the body of a function or of a loop, not of a try, switch, if, lambda or "
                   "another block.");
        }
        return exit;
    }

    void checkFunction(const Exit &exit) const {
        const FunctionDecl *function = exit.function;
        if (!function || !function->hasBody()) {
            refuse(codes::UnsupportedContext, "The statement is not in a function body.");
        }
        if (isInTemplate(context_, node(statement_))) {
            refuse(codes::TemplateInvolved, "The function is a template or a member of one.");
        }
        if (isa<CoroutineBodyStmt>(function->getBody())) {
            refuse(codes::ContainsCoroutineKeyword, "The function is a coroutine.");
        }
        if (const auto *method = dyn_cast<CXXMethodDecl>(function); method && method->getParent()->isLambda()) {
            refuse(codes::UnsupportedContext, "The statement is in a lambda.");
        }
        if (!exit.continuesLoop) {
            if (function->getDeclaredReturnType()->getContainedAutoType()) {
                refuse(codes::UnsupportedContext, "The function's return type is deduced.");
            }
            if (!function->getReturnType()->isVoidType()) {
                refuse(codes::NoGuardForm, "A bare return is only possible in a function that returns void.");
            }
        }
        if (containsLabelOrGoto(function->getBody())) {
            refuse(codes::UnsupportedContext, "The function uses a label or goto.");
        }
    }

    static bool containsLabelOrGoto(const Stmt *statement) {
        struct Finder : RecursiveASTVisitor<Finder> {
            bool found = false;
            bool VisitLabelStmt(LabelStmt * /*unused*/) { return found = true, false; }
            bool VisitGotoStmt(GotoStmt * /*unused*/) { return found = true, false; }
            bool VisitIndirectGotoStmt(IndirectGotoStmt * /*unused*/) { return found = true, false; }
        } finder;
        finder.TraverseStmt(const_cast<Stmt *>(statement));
        return finder.found;
    }

    void checkIfStatement() const {
        if (statement_->getElse()) {
            refuse(codes::NoGuardForm, "The if statement has an else.");
        }
        if (statement_->isConstexpr() || statement_->isConsteval()) {
            refuse(codes::UnsupportedContext, "An if constexpr or if consteval statement cannot be inverted.");
        }
        if (statement_->getInit() || statement_->getConditionVariable()) {
            refuse(codes::UnsupportedContext,
                   "The if statement declares a variable in its header, which would leave its scope.");
        }
        const auto *body = dyn_cast<CompoundStmt>(statement_->getThen());
        if (!body) {
            refuse(codes::UnsupportedLayout, "The body of the if statement must be a block in braces.");
        }
        if (body->body_empty()) {
            refuse(codes::UnsupportedLayout, "The body of the if statement is empty.");
        }
    }

    // Looks through implicit conversions; a class converted to bool means the written condition is not a scalar.
    static const Expr *writtenExpression(const Expr *expression, bool &convertsClass) {
        while (true) {
            if (const auto *cast = dyn_cast<ImplicitCastExpr>(expression)) {
                convertsClass = convertsClass || cast->getCastKind() == CK_UserDefinedConversion ||
                                cast->getCastKind() == CK_ConstructorConversion;
                expression = cast->getSubExpr();
            } else if (const auto *cleanups = dyn_cast<ExprWithCleanups>(expression)) {
                expression = cleanups->getSubExpr();
            } else if (const auto *constant = dyn_cast<ConstantExpr>(expression)) {
                expression = constant->getSubExpr();
            } else {
                return expression;
            }
        }
    }

    static const Expr *negatedOperand(const Expr *written) {
        if (const auto *unary = dyn_cast<UnaryOperator>(written); unary && unary->getOpcode() == UO_LNot) {
            return unary->getSubExpr();
        }
        if (const auto *call = dyn_cast<CXXOperatorCallExpr>(written); call && call->getOperator() == OO_Exclaim) {
            return call->getArg(0);
        }
        return nullptr;
    }

    static bool isPostfixForm(const Expr *written) {
        if (const auto *operatorCall = dyn_cast<CXXOperatorCallExpr>(written)) {
            return operatorCall->getOperator() == OO_Call || operatorCall->getOperator() == OO_Subscript;
        }
        if (isa<UserDefinedLiteral>(written)) {
            return false;
        }
        return isa<DeclRefExpr>(written) || isa<CallExpr>(written) || isa<MemberExpr>(written) ||
               isa<ArraySubscriptExpr>(written) || isa<ParenExpr>(written) || isa<CXXThisExpr>(written);
    }

    void checkConditionIsScalar(const Expr *condition) const {
        bool convertsClass = false;
        const Expr *written = writtenExpression(condition, convertsClass);
        if (const Expr *operand = negatedOperand(written)) {
            if (isa<CXXOperatorCallExpr>(written)) {
                refuse(codes::UnsupportedContext, "The condition calls an overloaded operator!.");
            }
            bool operandConvertsClass = false;
            written = writtenExpression(operand, operandConvertsClass);
            convertsClass = operandConvertsClass;
        }
        if (convertsClass || !written->getType()->isScalarType()) {
            refuse(codes::UnsupportedContext,
                   "The condition is not a bool, integer, floating-point, enumeration or pointer value: negating a "
                   "class type could call a different operator.");
        }
    }

    [[nodiscard]] std::vector<Replacement> negationEdits(const IfLayout &layout) const {
        auto wrap = [&] {
            return std::vector<Replacement>{
                {.offset = layout.conditionBegin, .length = 0, .newText = "!("},
                {.offset = layout.conditionEnd, .length = 0, .newText = ")"},
            };
        };
        auto prefix = [&] {
            return std::vector<Replacement>{{.offset = layout.conditionBegin, .length = 0, .newText = "!"}};
        };

        bool convertsClass = false;
        const Expr *written = writtenExpression(statement_->getCond(), convertsClass);
        auto beginOfWritten = fileOffsetOfLocation(context_, written->getBeginLoc());
        auto endOfWritten = endOfTokenAt(context_, written->getEndLoc());
        bool coversCondition = beginOfWritten && endOfWritten && beginOfWritten->file == file_ &&
                               beginOfWritten->offset == layout.conditionBegin && *endOfWritten == layout.conditionEnd;
        if (!coversCondition) {
            return naive_ ? prefix() : wrap();
        }
        if (const Expr *operand = negatedOperand(written); operand && text_[layout.conditionBegin] == '!') {
            bool ignored = false;
            const Expr *operandWritten = writtenExpression(operand, ignored);
            auto operandBegin = fileOffsetOfLocation(context_, operandWritten->getBeginLoc());
            auto operandEnd = endOfTokenAt(context_, operandWritten->getEndLoc());
            if (operandBegin && operandEnd && operandBegin->file == file_ && *operandEnd == layout.conditionEnd) {
                const auto *parenthesized = dyn_cast<ParenExpr>(operandWritten);
                if (!parenthesized) {
                    return {
                        {
                            .offset = layout.conditionBegin,
                            .length = operandBegin->offset - layout.conditionBegin,
                            .newText = "",
                        },
                    };
                }
                bool ignoredInner = false;
                const Expr *inner = writtenExpression(parenthesized->getSubExpr(), ignoredInner);
                auto innerBegin = fileOffsetOfLocation(context_, inner->getBeginLoc());
                auto innerEnd = endOfTokenAt(context_, inner->getEndLoc());
                if (innerBegin && innerEnd && innerBegin->file == file_ && *innerEnd <= layout.conditionEnd &&
                    text_.substr(*innerEnd, layout.conditionEnd - *innerEnd).find_first_not_of(" \t\r\n)") ==
                        std::string::npos) {
                    return {
                        {
                            .offset = layout.conditionBegin,
                            .length = innerBegin->offset - layout.conditionBegin,
                            .newText = "",
                        },
                        {.offset = *innerEnd, .length = layout.conditionEnd - *innerEnd, .newText = ""},
                    };
                }
            }
            return wrap();
        }
        return isPostfixForm(written) ? prefix() : wrap();
    }

    IfLayout findLayout(const CompoundStmt *enclosingBlock) const {
        IfLayout layout;
        layout.ifKeyword = offsetOf(statement_->getIfLoc(), "if statement");
        layout.openParenthesis = offsetOf(statement_->getLParenLoc(), "condition");
        layout.closeParenthesis = offsetOf(statement_->getRParenLoc(), "condition");
        const auto *body = cast<CompoundStmt>(statement_->getThen());
        layout.openBrace = offsetOf(body->getLBracLoc(), "opening brace");
        layout.closeBrace = offsetOf(body->getRBracLoc(), "closing brace");
        layout.enclosingCloseBrace = offsetOf(enclosingBlock->getRBracLoc(), "closing brace of the block");
        if (text_[layout.openBrace] != '{' || text_[layout.closeBrace] != '}') {
            refuse(codes::MacroInvolved, "A brace is written with a macro.");
        }
        auto conditionText = llvm::StringRef(text_).slice(layout.openParenthesis + 1, layout.closeParenthesis);
        auto trimmed = conditionText.ltrim(" \t\r\n");
        layout.conditionBegin = layout.openParenthesis + 1 + (conditionText.size() - trimmed.size());
        layout.conditionEnd = layout.conditionBegin + trimmed.rtrim(" \t\r\n").size();
        auto betweenParenthesisAndBrace = llvm::StringRef(text_).slice(layout.closeParenthesis + 1, layout.openBrace);
        if (betweenParenthesisAndBrace.find_first_not_of(" \t\r\n") != llvm::StringRef::npos) {
            refuse(codes::UnsupportedLayout, "Something other than whitespace is between the condition and the brace.");
        }
        layout.braceOnItsOwnLine = betweenParenthesisAndBrace.contains('\n');
        return layout;
    }

    void checkLayoutSafety(const IfLayout &layout) const {
        auto header = text_.substr(layout.ifKeyword, layout.openBrace - layout.ifKeyword);
        if (containsComment(header)) {
            refuse(codes::UnsupportedLayout, "The if statement has a comment in its header.");
        }
        for (auto [begin, end] : unit_.macroExpansionRanges[file_]) {
            if (begin < layout.openBrace + 1 && layout.ifKeyword < end) {
                refuse(codes::MacroInvolved, "The if statement's header involves a macro.");
            }
        }
        auto region = text_.substr(layout.ifKeyword, layout.enclosingCloseBrace - layout.ifKeyword);
        if (hasPreprocessorDirective(region)) {
            refuse(codes::PreprocessorRegion,
                   "A preprocessor directive is inside the if statement or between it and the end of its block, so "
                   "other configurations may have code after it.");
        }
        if (region.find("\\\n") != std::string::npos || region.find("\\\r\n") != std::string::npos) {
            refuse(codes::UnsupportedLayout, "The if statement has a line continuation.");
        }
        if (hasLiteralSpanningLines(region)) {
            refuse(codes::UnsupportedLayout,
                   "The if statement has a string literal that spans lines, which un-indenting would change.");
        }
        if (llvm::StringRef(text_)
                .slice(layout.closeBrace + 1, layout.enclosingCloseBrace)
                .find_first_not_of(" \t\r\n") != llvm::StringRef::npos) {
            refuse(codes::UnsupportedLayout, "Something other than whitespace follows the if statement in its block.");
        }
    }

    void checkBraceLines(const IfLayout &layout) const {
        if (!restOfLineIsBlank(text_, layout.openBrace + 1)) {
            refuse(codes::UnsupportedLayout, "The opening brace is not last on its line.");
        }
        if (layout.braceOnItsOwnLine && !indentationIfFirstOnLine(text_, layout.openBrace)) {
            refuse(codes::UnsupportedLayout, "The opening brace shares its line with other text.");
        }
        if (!indentationIfFirstOnLine(text_, layout.closeBrace) || !restOfLineIsBlank(text_, layout.closeBrace + 1)) {
            refuse(codes::UnsupportedLayout, "The closing brace is not alone on its line.");
        }
    }

    // Removes one level of indentation from each line of the body; lines are only inside the braces.
    [[nodiscard]] std::vector<Replacement> dedentEdits(const IfLayout &layout) const {
        auto ifIndentation = indentationIfFirstOnLine(text_, layout.ifKeyword);
        if (!ifIndentation) {
            refuse(codes::UnsupportedLayout, "The if statement does not start its line.");
        }
        unsigned bodyBegin = endOfLine(text_, layout.openBrace) + 1;
        unsigned bodyEnd = startOfLine(text_, layout.closeBrace);
        auto isBlank = [&](unsigned begin, unsigned end) {
            return llvm::StringRef(text_).slice(begin, end).find_first_not_of(" \t\r") == llvm::StringRef::npos;
        };
        std::string unit;
        for (unsigned lineBegin = bodyBegin; lineBegin < bodyEnd; lineBegin = endOfLine(text_, lineBegin) + 1) {
            unsigned lineEnd = endOfLine(text_, lineBegin);
            if (isBlank(lineBegin, lineEnd)) {
                continue;
            }
            auto indentation = llvm::StringRef(text_).slice(lineBegin, lineEnd);
            indentation = indentation.take_while([](char character) { return character == ' ' || character == '\t'; });
            if (!indentation.starts_with(*ifIndentation) || indentation.size() == ifIndentation->size()) {
                refuse(codes::UnsupportedLayout, "The body is not indented deeper than the if statement.");
            }
            unit = indentation.drop_front(ifIndentation->size()).str();
            break;
        }
        if (unit.empty()) {
            refuse(codes::UnsupportedLayout, "The body has no statement line.");
        }
        std::vector<Replacement> edits;
        const std::string prefix = *ifIndentation + unit;
        for (unsigned lineBegin = bodyBegin; lineBegin < bodyEnd; lineBegin = endOfLine(text_, lineBegin) + 1) {
            unsigned lineEnd = endOfLine(text_, lineBegin);
            if (isBlank(lineBegin, lineEnd)) {
                continue;
            }
            if (text_.compare(lineBegin, prefix.size(), prefix) != 0) {
                refuse(codes::UnsupportedLayout, "A line of the body is not indented one level deeper than the if.");
            }
            edits.push_back({
                .offset = lineBegin + static_cast<unsigned>(ifIndentation->size()),
                .length = static_cast<unsigned>(unit.size()),
                .newText = "",
            });
        }
        if (!naive_ && layout.braceOnItsOwnLine) {
            auto body = text_.substr(bodyBegin, bodyEnd - bodyBegin);
            if (textUsesLineOrCounterMacros(unit_.unit->getPreprocessor(), body)) {
                refuse(codes::MacroInvolved, "The body uses __LINE__ or __COUNTER__, and removing the brace line "
                                             "would change it.");
            }
        }
        return edits;
    }

    void refuseCoroutine() const {
        const auto *function = enclosingFunctionOf(context_, node(statement_));
        if (function && function->hasBody() && isa<CoroutineBodyStmt>(function->getBody())) {
            refuse(codes::ContainsCoroutineKeyword, "The function is a coroutine.");
        }
    }

    RefactoringResult introduce() {
        if (!naive_) {
            refuseCoroutine();
        }
        Exit exit = findExit();
        if (!naive_) {
            checkFunction(exit);
            checkIfStatement();
            checkConditionIsScalar(statement_->getCond());
        }
        if (!dyn_cast_or_null<CompoundStmt>(statement_->getThen())) {
            refuse(codes::UnsupportedLayout, "The body of the if statement must be a block in braces.");
        }
        IfLayout layout = findLayout(exit.enclosingBlock);
        if (!naive_) {
            checkLayoutSafety(layout);
        }
        checkBraceLines(layout);

        EditPlan plan(workspace_);
        auto add = [&](const Replacement &replacement) {
            if (!plan.replace(file_, replacement.offset, replacement.length, replacement.newText)) {
                refuse(codes::UnsupportedLayout, "The edits overlap.");
            }
        };
        for (const auto &edit : negationEdits(layout)) {
            add(edit);
        }
        const char *guard = exit.continuesLoop && !naive_ ? " continue;" : " return;";
        add({
            .offset = layout.closeParenthesis + 1,
            .length = layout.openBrace + 1 - (layout.closeParenthesis + 1),
            .newText = guard,
        });
        for (const auto &edit : dedentEdits(layout)) {
            add(edit);
        }
        unsigned closeLineBegin = startOfLine(text_, layout.closeBrace);
        unsigned closeLineEnd = endOfLine(text_, layout.closeBrace);
        if (closeLineEnd < text_.size()) {
            ++closeLineEnd;
        }
        add({.offset = closeLineBegin, .length = closeLineEnd - closeLineBegin, .newText = ""});

        if (!naive_) {
            if (auto refusal = verifyEditPlan(workspace_, loaded_, plan, {}, "introducing the guard clause")) {
                return RefactoringResult::refused(workspace_.root(), *refusal);
            }
        }
        return RefactoringResult::success(workspace_.root(), protocolEdits(workspace_, plan.edits()));
    }
};

// The innermost if statement whose header (from the if keyword to the closing parenthesis) holds the cursor.
struct IfAtCursorFinder : RecursiveASTVisitor<IfAtCursorFinder> {
    ASTContext *context = nullptr;
    std::string file;
    unsigned cursor = 0;
    const IfStmt *found = nullptr;
    unsigned foundBegin = 0;

    bool VisitIfStmt(IfStmt *statement) {
        auto begin = fileOffsetOfLocation(*context, statement->getIfLoc());
        auto end = fileOffsetOfLocation(*context, statement->getRParenLoc());
        if (begin && end && begin->file == file && end->file == file && begin->offset <= cursor &&
            cursor <= end->offset + 1 && (!found || begin->offset >= foundBegin)) {
            found = statement;
            foundBegin = begin->offset;
        }
        return true;
    }
};

} // namespace

static RefactoringResult introduceGuardClauseAnalyzedInOneTranslationUnit(const Workspace &workspace,
                                                                          const IntroduceGuardClauseRequest &request) {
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
    for (auto &unit : loaded.units) {
        if (!unitCovers(unit, file)) {
            continue;
        }
        IfAtCursorFinder finder;
        finder.context = &unit.unit->getASTContext();
        finder.file = file;
        finder.cursor = *cursor;
        finder.TraverseDecl(finder.context->getTranslationUnitDecl());
        if (finder.found) {
            return GuardClauseIntroducer(workspace, loaded, unit, finder.found, file, text, request.naive).run();
        }
    }
    return refuse(makeRefusal(codes::NoGuardForm, "The cursor is not on an if statement.",
                              rangeOf(workspace, FileOffset{.file = file, .offset = *cursor})));
}

RefactoringResult introduceGuardClause(const Workspace &workspace, const IntroduceGuardClauseRequest &request) {
    if (request.naive) {
        return introduceGuardClauseAnalyzedInOneTranslationUnit(workspace, request);
    }
    return sameInEveryTranslationUnit(workspace, request.file, [&](const Workspace &each) {
        return introduceGuardClauseAnalyzedInOneTranslationUnit(each, request);
    });
}

} // namespace riktig
