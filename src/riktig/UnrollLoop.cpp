#include "UnrollLoop.h"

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
#include "llvm/ADT/APSInt.h"
#include "llvm/ADT/StringExtras.h"

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

constexpr size_t MaximumIterations = 10;

struct LoopFinder : RecursiveASTVisitor<LoopFinder> {
    ASTContext *context = nullptr;
    std::string file;
    unsigned cursor = 0;
    const Stmt *loop = nullptr;

    void consider(const Stmt *candidate, SourceLocation forLocation, const Stmt *body) {
        if (loop) {
            return;
        }
        auto begin = fileOffsetOfLocation(*context, forLocation);
        auto bodyBegin = fileOffsetOfLocation(*context, body->getBeginLoc());
        if (begin && bodyBegin && begin->file == file && bodyBegin->file == file && begin->offset <= cursor &&
            cursor <= bodyBegin->offset) {
            loop = candidate;
        }
    }
    bool VisitForStmt(ForStmt *statement) {
        consider(statement, statement->getForLoc(), statement->getBody());
        return true;
    }
    bool VisitCXXForRangeStmt(CXXForRangeStmt *statement) {
        consider(statement, statement->getForLoc(), statement->getBody());
        return true;
    }
};

// A literal written in the source, with an optional minus sign.
std::optional<std::string> literalText(ASTContext &context, const Expr *expression, const std::string &text) {
    const Expr *inner = expression->IgnoreParenImpCasts();
    if (const auto *unary = dyn_cast<UnaryOperator>(inner); unary && unary->getOpcode() == UO_Minus) {
        inner = unary->getSubExpr()->IgnoreParenImpCasts();
        if (!isa<IntegerLiteral, FloatingLiteral>(inner)) {
            return std::nullopt;
        }
    }
    if (!isa<IntegerLiteral, FloatingLiteral, CharacterLiteral, CXXBoolLiteralExpr, StringLiteral>(inner)) {
        return std::nullopt;
    }
    auto range = fileRangeOf(context, expression->IgnoreParenImpCasts()->getSourceRange());
    if (!range) {
        return std::nullopt;
    }
    return text.substr(range->begin, range->end - range->begin);
}

std::optional<long long> integerValue(const Expr *expression) {
    const Expr *inner = expression->IgnoreParenImpCasts();
    bool negative = false;
    if (const auto *unary = dyn_cast<UnaryOperator>(inner); unary && unary->getOpcode() == UO_Minus) {
        negative = true;
        inner = unary->getSubExpr()->IgnoreParenImpCasts();
    }
    const auto *literal = dyn_cast<IntegerLiteral>(inner);
    if (!literal || literal->getValue().getActiveBits() > 30) {
        return std::nullopt;
    }
    long long value = static_cast<long long>(literal->getValue().getZExtValue());
    return negative ? -value : value;
}

// Whether a break or continue in the statement leaves the loop being unrolled, or a label or case would repeat.
bool hasControlFlowOutOrDuplicates(const Stmt *statement, bool inInnerLoop, bool inInnerSwitch) {
    if (!statement) {
        return false;
    }
    if (isa<BreakStmt>(statement)) {
        return !inInnerLoop && !inInnerSwitch;
    }
    if (isa<ContinueStmt>(statement)) {
        return !inInnerLoop;
    }
    if (isa<GotoStmt, IndirectGotoStmt, LabelStmt>(statement)) {
        return true;
    }
    if (isa<CaseStmt, DefaultStmt>(statement) && !inInnerSwitch) {
        return true;
    }
    bool loopHere = isa<ForStmt, WhileStmt, DoStmt, CXXForRangeStmt>(statement);
    bool switchHere = isa<SwitchStmt>(statement);
    for (const Stmt *child : statement->children()) {
        if (hasControlFlowOutOrDuplicates(child, inInnerLoop || loopHere, inInnerSwitch || switchHere)) {
            return true;
        }
    }
    return false;
}

struct BodyHazards : RecursiveASTVisitor<BodyHazards> {
    bool staticLocal = false;
    bool closureOrLocalType = false;
    bool coroutine = false;
    [[nodiscard]] bool visitLambdaBodies() const { return true; }
    bool VisitVarDecl(VarDecl *variable) {
        if (variable->isStaticLocal() || variable->getTLSKind() != VarDecl::TLS_None) {
            staticLocal = true;
        }
        return true;
    }
    bool VisitLambdaExpr(LambdaExpr * /*unused*/) { return closureOrLocalType = true; }
    bool VisitTagDecl(TagDecl * /*unused*/) { return closureOrLocalType = true; }
    bool VisitCoawaitExpr(CoawaitExpr * /*unused*/) {
        coroutine = true;
        return true;
    }
    bool VisitCoyieldExpr(CoyieldExpr * /*unused*/) {
        coroutine = true;
        return true;
    }
};

// Every use of the variable is a plain read of its value.
struct VariableUses : RecursiveASTVisitor<VariableUses> {
    ASTContext *context = nullptr;
    const VarDecl *variable = nullptr;
    bool onlyReads = true;
    bool VisitDeclRefExpr(DeclRefExpr *reference) {
        if (reference->getDecl() != variable) {
            return true;
        }
        DynTypedNode node = DynTypedNode::create(*static_cast<const Expr *>(reference));
        while (true) {
            auto parents = context->getParents(node);
            if (parents.size() != 1) {
                onlyReads = false;
                return true;
            }
            if (const auto *parent = parents[0].get<ParenExpr>()) {
                node = DynTypedNode::create(*parent);
                continue;
            }
            const auto *cast = parents[0].get<ImplicitCastExpr>();
            if (!cast || cast->getCastKind() != CK_LValueToRValue) {
                onlyReads = false;
            }
            return true;
        }
    }
};

} // namespace

RefactoringResult unrollLoop(const Workspace &workspace, const UnrollLoopRequest &request) {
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
    const Stmt *loop = nullptr;
    for (auto &candidate : loaded.units) {
        if (!unitCovers(candidate, file)) {
            continue;
        }
        LoopFinder finder;
        finder.context = &candidate.unit->getASTContext();
        finder.file = file;
        finder.cursor = *cursor;
        finder.TraverseDecl(finder.context->getTranslationUnitDecl());
        if (finder.loop) {
            unit = &candidate;
            loop = finder.loop;
            break;
        }
    }
    if (!loop) {
        return refuse(makeRefusal(codes::NotAnUnrollableLoop, "The cursor is not on the header of a for loop.",
                                  here(*cursor), "Put the cursor on the `for` keyword."));
    }
    ASTContext &context = unit->unit->getASTContext();
    auto problem = [&](const char *code, std::string message, unsigned offset = 0, unsigned length = 0) {
        return refuse(makeRefusal(code, std::move(message), here(offset ? offset : *cursor, length)));
    };

    auto loopRange = fileRangeOf(context, loop->getSourceRange());
    if (!loopRange || loopRange->file != file) {
        return problem(codes::MacroInvolved, "The loop is written with a macro.");
    }
    if (!request.naive && isInTemplate(context, DynTypedNode::create(*loop))) {
        return problem(codes::TemplateInvolved, "The loop is in a template.", loopRange->begin);
    }
    const Stmt *body = isa<ForStmt>(loop) ? cast<ForStmt>(loop)->getBody() : cast<CXXForRangeStmt>(loop)->getBody();
    auto bodyRange = fileRangeOf(context, body->getSourceRange());
    if (!bodyRange || !isa<CompoundStmt>(body)) {
        return problem(codes::UnsupportedContext, "The loop body must be a block written in the file.",
                       loopRange->begin);
    }
    std::string bodyText = text.substr(bodyRange->begin, bodyRange->end - bodyRange->begin);

    std::string declaredType;
    std::string variableName;
    std::vector<std::string> bindings; // the initializer of each copy's variable
    const VarDecl *variable = nullptr;

    if (const auto *counting = dyn_cast<ForStmt>(loop)) {
        const auto *declarationStatement = dyn_cast_or_null<DeclStmt>(counting->getInit());
        if (!declarationStatement || !declarationStatement->isSingleDecl() ||
            !isa<VarDecl>(declarationStatement->getSingleDecl())) {
            return problem(codes::NotAnUnrollableLoop, "The loop does not declare one counter in its first clause.",
                           loopRange->begin);
        }
        variable = cast<VarDecl>(declarationStatement->getSingleDecl());
        auto first = variable->getInit() ? integerValue(variable->getInit()) : std::nullopt;
        const auto *condition = dyn_cast_or_null<BinaryOperator>(counting->getCond());
        auto *conditionVariable =
            condition ? dyn_cast<DeclRefExpr>(condition->getLHS()->IgnoreParenImpCasts()) : nullptr;
        auto limit = condition ? integerValue(condition->getRHS()) : std::nullopt;
        std::optional<long long> step;
        if (const auto *increment = dyn_cast_or_null<UnaryOperator>(counting->getInc())) {
            auto *target = dyn_cast<DeclRefExpr>(increment->getSubExpr()->IgnoreParenImpCasts());
            if (target && target->getDecl() == variable && increment->isIncrementDecrementOp()) {
                step = increment->isIncrementOp() ? 1 : -1;
            }
        } else if (const auto *compound = dyn_cast_or_null<CompoundAssignOperator>(counting->getInc())) {
            auto *target = dyn_cast<DeclRefExpr>(compound->getLHS()->IgnoreParenImpCasts());
            auto amount = integerValue(compound->getRHS());
            if (target && target->getDecl() == variable && amount && *amount > 0 &&
                (compound->getOpcode() == BO_AddAssign || compound->getOpcode() == BO_SubAssign)) {
                step = compound->getOpcode() == BO_AddAssign ? *amount : -*amount;
            }
        }
        if (!first || !limit || !step || !conditionVariable || conditionVariable->getDecl() != variable ||
            !variable->getType()->isIntegerType() || variable->getType()->isBooleanType() ||
            variable->getType()->isCharType() || variable->getType().isConstQualified()) {
            return problem(codes::NotAnUnrollableLoop,
                           "Only counting loops over integer literals are supported: for (int i = 0; i < 3; ++i).",
                           loopRange->begin);
        }
        QualType counterType = variable->getType();
        if (!request.naive && counterType->getContainedDeducedType() &&
            !clang::ASTContext::hasSameUnqualifiedType(counterType, context.IntTy)) {
            return problem(codes::NotAnUnrollableLoop,
                           "The counter's type is deduced from a literal with a suffix, which the copies would not "
                           "repeat.",
                           loopRange->begin);
        }
        // The compiler converts both sides of the comparison to one type, such as `unsigned`, in which -1 is large.
        QualType comparedType = condition->getLHS()->getType();
        if (!request.naive && !comparedType->isIntegerType()) {
            return problem(codes::NotAnUnrollableLoop, "The loop condition does not compare integers.",
                           loopRange->begin);
        }
        auto valueIn = [&](QualType type, long long value) {
            llvm::APSInt wide(llvm::APInt(256, static_cast<uint64_t>(value), /*isSigned=*/true), /*isUnsigned=*/false);
            if (request.naive) {
                return wide;
            }
            auto converted = wide.extOrTrunc(context.getIntWidth(type));
            converted.setIsUnsigned(type->isUnsignedIntegerOrEnumerationType());
            return converted;
        };
        auto converted = [&](QualType type, const llvm::APSInt &value) {
            if (request.naive) {
                return value;
            }
            auto result = value.extOrTrunc(context.getIntWidth(type));
            result.setIsUnsigned(type->isUnsignedIntegerOrEnumerationType());
            return result;
        };
        const llvm::APSInt comparedLimit = valueIn(comparedType, *limit);
        std::vector<llvm::APSInt> values;
        llvm::APSInt current = valueIn(counterType, *first);
        bool overflowed = false;
        auto advance = [&] {
            // Wide enough for any counter plus a step, so the sum is exact before it is converted back.
            auto exact = current.extOrTrunc(256);
            exact.setIsUnsigned(false);
            exact += llvm::APSInt(llvm::APInt(256, static_cast<uint64_t>(*step), /*isSigned=*/true), false);
            auto next = converted(counterType, exact);
            overflowed = !request.naive && counterType->isSignedIntegerOrEnumerationType() &&
                         !llvm::APSInt::isSameValue(next, exact);
            current = next;
        };
        auto holds = [&](const llvm::APSInt &counter) {
            auto value = converted(comparedType, counter);
            switch (condition->getOpcode()) {
            case BO_LT:
                return value < comparedLimit;
            case BO_LE:
                return value <= comparedLimit;
            case BO_GT:
                return value > comparedLimit;
            case BO_GE:
                return value >= comparedLimit;
            case BO_NE:
                return value != comparedLimit;
            default:
                return false;
            }
        };
        if (condition->getOpcode() != BO_LT && condition->getOpcode() != BO_LE && condition->getOpcode() != BO_GT &&
            condition->getOpcode() != BO_GE && condition->getOpcode() != BO_NE) {
            return problem(codes::NotAnUnrollableLoop, "The loop condition is not a comparison with a literal.",
                           loopRange->begin);
        }
        while (holds(current) && values.size() <= MaximumIterations && !overflowed) {
            values.push_back(current);
            advance();
        }
        if (overflowed) {
            return problem(codes::NotAnUnrollableLoop, "The counter overflows its type.", loopRange->begin);
        }
        if (values.empty() || (values.size() > MaximumIterations && !request.naive)) {
            return problem(codes::IterationCount,
                           values.empty() ? "The loop never runs, so unrolling would delete it."
                                          : "The loop runs more than " + std::to_string(MaximumIterations) + " times.",
                           loopRange->begin);
        }
        if (values.size() > MaximumIterations) {
            values.resize(MaximumIterations);
        }
        for (const auto &value : values) {
            bindings.push_back(llvm::toString(value, 10));
        }
        if (!request.naive) {
            VariableUses uses;
            uses.context = &context;
            uses.variable = variable;
            uses.TraverseStmt(const_cast<Stmt *>(body));
            if (!uses.onlyReads) {
                return problem(codes::LoopVariableModified,
                               "The body assigns the counter, takes its address, or binds a reference to it.",
                               bodyRange->begin);
            }
        }
    } else {
        const auto *ranged = cast<CXXForRangeStmt>(loop);
        variable = ranged->getLoopVariable();
        if (ranged->getInit() || variable->getType()->isReferenceType()) {
            return problem(codes::NotAnUnrollableLoop,
                           "Only a loop that copies each element of a braced list of literals is supported.",
                           loopRange->begin);
        }
        struct ListFinder : RecursiveASTVisitor<ListFinder> {
            const InitListExpr *list = nullptr;
            bool VisitInitListExpr(InitListExpr *found) {
                if (!list) {
                    list = found;
                }
                return true;
            }
        } finder;
        finder.TraverseStmt(const_cast<Expr *>(ranged->getRangeInit()));
        auto listRange = finder.list ? fileRangeOf(context, finder.list->getSourceRange()) : std::nullopt;
        auto initRange = fileRangeOf(context, ranged->getRangeInit()->getSourceRange());
        if (!listRange || !initRange || listRange->begin != initRange->begin || listRange->end != initRange->end ||
            text[listRange->begin] != '{') {
            return problem(codes::NotAnUnrollableLoop, "The range is not a braced list of literals.", loopRange->begin);
        }
        for (const Expr *element : finder.list->inits()) {
            auto literal = literalText(context, element, text);
            if (!literal) {
                return problem(codes::NotAnUnrollableLoop, "An element of the list is not a literal.",
                               listRange->begin);
            }
            bindings.push_back(*literal);
        }
        if (bindings.empty() || (bindings.size() > MaximumIterations && !request.naive)) {
            return problem(codes::IterationCount,
                           bindings.empty()
                               ? "The loop never runs, so unrolling would delete it."
                               : "The loop runs more than " + std::to_string(MaximumIterations) + " times.",
                           loopRange->begin);
        }
    }

    variableName = variable->getNameAsString();
    auto variableBegin = fileOffsetOfLocation(context, variable->getBeginLoc());
    auto variableNameAt = fileOffsetOfLocation(context, variable->getLocation());
    if (!variableBegin || !variableNameAt || variableBegin->file != file || variableName.empty()) {
        return problem(codes::NotAnUnrollableLoop, "The loop variable is not written plainly.", loopRange->begin);
    }
    declaredType = llvm::StringRef(text).slice(variableBegin->offset, variableNameAt->offset).rtrim().str();
    if (declaredType.empty() || declaredType.find_first_of("&*[(") != std::string::npos) {
        return problem(codes::NotAnUnrollableLoop, "The loop variable's type is not a plain value type.",
                       loopRange->begin);
    }

    if (!request.naive) {
        auto headerEnd = bodyRange->begin;
        if (containsComment(text.substr(loopRange->begin, headerEnd - loopRange->begin))) {
            return problem(codes::UnsupportedContext, "The loop header has a comment, which would be lost.",
                           loopRange->begin);
        }
        auto parents = context.getParents(*loop);
        if (parents.size() != 1 || !parents[0].get<CompoundStmt>()) {
            return problem(codes::UnsupportedContext, "The loop must be a statement of a block, not a branch or label.",
                           loopRange->begin);
        }
        if (!indentationIfFirstOnLine(text, loopRange->begin) || !restOfLineIsBlank(text, loopRange->end)) {
            return problem(codes::UnsupportedContext, "The loop must start and end on its own lines.",
                           loopRange->begin);
        }
        if (hasControlFlowOutOrDuplicates(body, false, false)) {
            return problem(codes::NonLocalControlFlow,
                           "A break or continue leaves the loop, or a label, goto or case would be repeated.",
                           bodyRange->begin);
        }
        if (hasPreprocessorDirective(bodyText)) {
            return problem(codes::PreprocessorRegion, "The body contains a preprocessor directive.", bodyRange->begin);
        }
        if (textUsesLineOrCounterMacros(unit->unit->getPreprocessor(), bodyText)) {
            return problem(codes::MacroInvolved,
                           "The body uses __LINE__ or __COUNTER__, directly or through a macro, whose value would "
                           "differ in each copy.",
                           bodyRange->begin);
        }
        BodyHazards hazards;
        hazards.TraverseStmt(const_cast<Stmt *>(body));
        if (hazards.staticLocal) {
            return problem(codes::UnsupportedContext,
                           "The body declares a static local, whose single initialization would become several.",
                           bodyRange->begin);
        }
        if (hazards.closureOrLocalType) {
            return problem(codes::UnsupportedContext,
                           "The body has a lambda or declares a type, which would be a different type in each copy.",
                           bodyRange->begin);
        }
        if (hazards.coroutine) {
            return problem(codes::ContainsCoroutineKeyword, "The body uses a coroutine keyword.", bodyRange->begin);
        }
    }

    auto indentation = indentationIfFirstOnLine(text, loopRange->begin).value_or("");
    std::string unitIndent = indentationUnit(indentation);
    bool bodyStartsLine = bodyText.size() > 1 && (bodyText[1] == '\n' || bodyText[1] == '\r');
    std::string newline = bodyText.size() > 2 && bodyText[1] == '\r' ? "\r\n" : "\n";
    std::string replacement;
    for (size_t index = 0; index < bindings.size(); ++index) {
        std::string declaration = declaredType + " " + variableName + " = " + bindings[index] + ";";
        if (index > 0) {
            replacement += newline + indentation;
        }
        std::string rest = bodyText.substr(1);
        if (bodyStartsLine) {
            replacement += "{" + newline + indentation + unitIndent + declaration + rest;
        } else {
            replacement += "{ " + declaration + rest;
        }
    }
    EditMap edits;
    edits.add(
        file,
        Replacement{.offset = loopRange->begin, .length = loopRange->end - loopRange->begin, .newText = replacement});
    if (auto refusal = verifyCompiles(workspace, edits, "unrolling the loop")) {
        return refuse(*refusal);
    }
    return RefactoringResult::success(workspace.root(), protocolEdits(workspace, edits));
}

} // namespace riktig
