#include "Support.h"

#include "RawTokens.h"
#include "RefusalCodes.h"

#include "clang/AST/CXXInheritance.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/StmtCXX.h"
#include "clang/Basic/Builtins.h"
#include "clang/Lex/MacroInfo.h"
#include "clang/Lex/Preprocessor.h"

#include <algorithm>
#include <set>

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

std::optional<RefusalReason> verifyCompiles(const Workspace &workspace, const EditMap &edits,
                                            const std::string &refactoringName) {
    auto overlay = applyEdits(workspace, edits);
    auto parsedAfter = parse(workspace, overlay);
    if (!parsedAfter.parsedEveryTranslationUnit || !parsedAfter.errors.empty()) {
        std::string firstError =
            parsedAfter.errors.empty() ? "a translation unit could not be parsed" : parsedAfter.errors[0];
        return makeRefusal(codes::WouldIntroduceErrors,
                           "After " + refactoringName + ", the code would not compile: " + firstError + ".");
    }
    return std::nullopt;
}

bool isFloatingPointOperationRewrittenAcrossStatements(const ASTContext &context, const Stmt *statement) {
    FPOptions options;
    if (const auto *binary = dyn_cast<BinaryOperator>(statement)) {
        if (!binary->getLHS()->getType()->hasFloatingRepresentation() &&
            !binary->getRHS()->getType()->hasFloatingRepresentation()) {
            return false;
        }
        options = binary->getFPFeaturesInEffect(context.getLangOpts());
    } else if (const auto *unary = dyn_cast<UnaryOperator>(statement)) {
        if (!unary->getSubExpr()->getType()->hasFloatingRepresentation()) {
            return false;
        }
        options = unary->getFPFeaturesInEffect(context.getLangOpts());
    } else {
        return false;
    }
    return options.getFPContractMode() == LangOptions::FPM_Fast ||
           options.getFPContractMode() == LangOptions::FPM_FastHonorPragmas || options.getAllowFPReassociate() ||
           options.getAllowReciprocal() || options.getAllowApproxFunc() || options.getNoHonorNaNs() ||
           options.getNoHonorInfs() || options.getNoSignedZero();
}

bool unitCovers(const TranslationUnitBindings &unit, const std::string &file) {
    return unit.workspaceFiles.contains(file) || unit.mainFile == file;
}

namespace {

std::set<std::string> fileAndEditedFiles(const Workspace &workspace, const std::string &file,
                                         const RefactoringResult &result) {
    std::set<std::string> files{workspace.absolutePath(file)};
    for (const auto &edit : result.edits) {
        files.insert(workspace.absolutePath(edit.file));
    }
    return files;
}

bool reads(const TranslationUnitFacts &facts, const std::string &file) {
    auto identity = identityOfFile(file);
    return facts.filesRead.contains(file) || (identity && facts.namesByIdentity.contains(*identity));
}

// The translation units that read one of the files, under any name, as far as parsing the files on disk showed.
std::vector<std::string> translationUnitsThatRead(const Workspace &workspace, const std::set<std::string> &files) {
    std::vector<std::string> result;
    for (const auto &translationUnit : workspace.translationUnits()) {
        auto facts = workspace.factsSeenWhenParsed().find(translationUnit);
        if (facts != workspace.factsSeenWhenParsed().end() &&
            llvm::any_of(files, [&](const std::string &file) { return reads(facts->second, file); })) {
            result.push_back(translationUnit);
        }
    }
    return result;
}

// The tool tells files apart by their names: it analyzes a file by the name each translation unit reads it by, and
// edits it by one name. A file that a translation unit reads by another name, through a symbolic link, a hard link, or
// another case of the name on a file system that ignores case, would escape the checks of that translation unit.
std::optional<RefusalReason> problemWithFileReadUnderAnotherName(const Workspace &workspace,
                                                                 const std::set<std::string> &files) {
    // On Windows, a file's identity is that of its path with links resolved, which tells hard links apart.
    for (const auto &file : files) {
        llvm::sys::fs::file_status status;
        if (!llvm::sys::fs::status(file, status) && status.getLinkCount() > 1) {
            return makeRefusal(codes::FileReadUnderAnotherName,
                               workspace.displayPath(file) +
                                   " has another name, a hard link, which a translation unit could read it by. The "
                                   "tool tells files apart by name, so it does not refactor a file that has hard "
                                   "links.");
        }
    }
    for (const auto &translationUnit : workspace.translationUnits()) {
        auto facts = workspace.factsSeenWhenParsed().find(translationUnit);
        if (facts == workspace.factsSeenWhenParsed().end()) {
            continue;
        }
        if (facts->second.fileOfUnknownIdentity) {
            return makeRefusal(codes::FileReadUnderAnotherName,
                               "The tool cannot tell which file on disk " +
                                   workspace.displayPath(*facts->second.fileOfUnknownIdentity) +
                                   " is, which the translation unit of " + workspace.displayPath(translationUnit) +
                                   " reads, so it cannot tell whether that is a file the refactoring changes.");
        }
        for (const auto &file : files) {
            auto identity = identityOfFile(file);
            if (!identity) {
                if (llvm::sys::fs::exists(file)) {
                    return makeRefusal(codes::FileReadUnderAnotherName,
                                       "The tool cannot tell which file on disk " + workspace.displayPath(file) +
                                           " is, so it cannot tell which translation units read it.");
                }
                continue;
            }
            auto names = facts->second.namesByIdentity.find(*identity);
            if (names == facts->second.namesByIdentity.end()) {
                continue;
            }
            for (const auto &name : names->second) {
                if (name != file) {
                    return makeRefusal(
                        codes::FileReadUnderAnotherName,
                        "The translation unit of " + workspace.displayPath(translationUnit) + " reads " +
                            workspace.displayPath(file) + " by another name, " + workspace.displayPath(name) +
                            ", through a symbolic link, a hard link, or another case of the name. The tool tells "
                            "files apart by name, so it cannot check the file as that translation unit compiles it; "
                            "use one name for the file in every #include, -I and compile command.");
                }
            }
        }
    }
    return std::nullopt;
}

bool sameEdits(const RefactoringResult &first, const RefactoringResult &second) {
    return first.succeeded == second.succeeded &&
           std::ranges::equal(first.edits, second.edits, [](const TextEdit &one, const TextEdit &other) {
               return one.file == other.file && one.startOffset == other.startOffset &&
                      one.endOffset == other.endOffset && one.newText == other.newText;
           });
}

} // namespace

RefactoringResult checkedAgainstEveryTranslationUnit(const Workspace &workspace, const std::string &file,
                                                     RefactoringResult result) {
    auto files = fileAndEditedFiles(workspace, file, result);
    if (auto problem = problemWithFileReadUnderAnotherName(workspace, files)) {
        return RefactoringResult::refused(workspace.root(), std::move(*problem));
    }
    for (const auto &translationUnit : translationUnitsThatRead(workspace, files)) {
        if (!workspace.factsSeenWhenParsed().at(translationUnit).compiledAsCPlusPlus) {
            return RefactoringResult::refused(
                workspace.root(),
                makeRefusal(codes::UnsupportedLanguage,
                            "The translation unit of " + workspace.displayPath(translationUnit) +
                                " compiles the code as C. The tool refactors C++ only; C differs, such as in the "
                                "lifetime of a compound literal and the type of an operation on a bit-field."));
        }
    }
    return result;
}

RefactoringResult sameInEveryTranslationUnit(const Workspace &workspace, const std::string &file,
                                             const std::function<RefactoringResult(const Workspace &)> &refactor) {
    auto result = checkedAgainstEveryTranslationUnit(workspace, file, refactor(workspace));
    // The check of the tool's own result can fail when translation units disagree; then telling that is better.
    bool verificationFailed = !result.succeeded && !result.reasons.empty() &&
                              result.reasons.front().code == codes::InternalVerificationFailed;
    if (!result.succeeded && !verificationFailed) {
        return result;
    }
    // The code analyzed is in the file; the others that compile only an edited file, such as a header that gets the
    // declaration of a new member, see only text that the check after the change re-binds in every one.
    auto translationUnits = translationUnitsThatRead(workspace, {workspace.absolutePath(file)});
    if (translationUnits.size() < 2) {
        return result;
    }
    auto displayFile = workspace.displayPath(workspace.absolutePath(file));
    std::optional<RefactoringResult> firstAlone;
    for (const auto &translationUnit : translationUnits) {
        auto alone = refactor(workspace.withOnlyTranslationUnit(translationUnit));
        auto inThatUnit = "In the translation unit of " + workspace.displayPath(translationUnit) + ", one of " +
                          std::to_string(translationUnits.size()) + " that compile " + displayFile + ": ";
        if (result.succeeded && !alone.succeeded && !alone.reasons.empty()) {
            auto reason = alone.reasons.front();
            reason.message = inThatUnit + reason.message;
            return RefactoringResult::refused(workspace.root(), std::move(reason));
        }
        // When the run with every translation unit failed its own check, the runs with one each must still agree.
        if (result.succeeded ? !sameEdits(alone, result) : (firstAlone && !sameEdits(alone, *firstAlone))) {
            return RefactoringResult::refused(
                workspace.root(),
                makeRefusal(codes::TranslationUnitsDiffer,
                            inThatUnit + "the code means something else there than in another of them, such as "
                                         "through another overload, macro, constant or type, so the refactoring would "
                                         "change it differently there."));
        }
        if (!firstAlone) {
            firstAlone = std::move(alone);
        }
    }
    return result;
}

unsigned startOfLine(const std::string &text, unsigned offset) {
    auto found = llvm::StringRef(text).substr(0, offset).rfind('\n');
    return found == llvm::StringRef::npos ? 0 : static_cast<unsigned>(found) + 1;
}

unsigned endOfLine(const std::string &text, unsigned offset) {
    auto found = llvm::StringRef(text).find('\n', offset);
    return found == llvm::StringRef::npos ? static_cast<unsigned>(text.size()) : static_cast<unsigned>(found);
}

std::optional<std::string> indentationIfFirstOnLine(const std::string &text, unsigned offset) {
    auto lineStart = startOfLine(text, offset);
    auto indentation = text.substr(lineStart, offset - lineStart);
    if (llvm::StringRef(indentation).find_first_not_of(" \t") != llvm::StringRef::npos) {
        return std::nullopt;
    }
    return indentation;
}

std::string indentationUnit(const std::string &indentation) {
    return llvm::StringRef(indentation).contains('\t') ? "\t" : "    ";
}

bool restOfLineIsBlank(const std::string &text, unsigned offset) {
    auto rest = llvm::StringRef(text).slice(offset, endOfLine(text, offset));
    return rest.find_first_not_of(" \t\r") == llvm::StringRef::npos;
}

bool containsComment(const std::string &text) {
    llvm::StringRef rest = text;
    return rest.contains("/*") || rest.contains("//");
}

bool mentionsIdentifier(const std::string &text, const std::string &name) {
    bool found = false;
    forEachRawIdentifier(text, [&](const RawIdentifier &identifier) {
        if (identifier.text == name) {
            found = true;
        }
    });
    return found;
}

const Expr *withoutImplicit(const Expr *expression) {
    while (expression) {
        const auto *next = expression->IgnoreParenImpCasts();
        if (const auto *temporary = dyn_cast<MaterializeTemporaryExpr>(next)) {
            next = temporary->getSubExpr();
        } else if (const auto *bound = dyn_cast<CXXBindTemporaryExpr>(next)) {
            next = bound->getSubExpr();
        } else if (const auto *cleanups = dyn_cast<ExprWithCleanups>(next)) {
            next = cleanups->getSubExpr();
        } else if (const auto *constant = dyn_cast<ConstantExpr>(next)) {
            next = constant->getSubExpr();
        }
        if (next == expression) {
            return expression;
        }
        expression = next;
    }
    return expression;
}

// The operands whose value the expression gives as its own, with no operation that code generation would emit between
// them, so that clang can fuse a multiplication among them with an addition around the expression: the operand of what
// it looks through when it ignores parentheses, of a cast, a sign, `__real__` and a braced initializer of one value,
// the right operand of a comma, and the branches of a conditional expression.
static llvm::SmallVector<const Expr *, 2> operandsThatGiveTheirValue(const Expr *expression) {
    if (const auto *parentheses = dyn_cast<ParenExpr>(expression)) {
        return {parentheses->getSubExpr()};
    }
    if (const auto *selection = dyn_cast<GenericSelectionExpr>(expression)) {
        return selection->isResultDependent() ? llvm::SmallVector<const Expr *, 2>{}
                                              : llvm::SmallVector<const Expr *, 2>{selection->getResultExpr()};
    }
    if (const auto *choice = dyn_cast<ChooseExpr>(expression)) {
        return choice->isConditionDependent() ? llvm::SmallVector<const Expr *, 2>{}
                                              : llvm::SmallVector<const Expr *, 2>{choice->getChosenSubExpr()};
    }
    if (const auto *conversion = dyn_cast<CastExpr>(expression)) {
        return {conversion->getSubExpr()};
    }
    if (const auto *full = dyn_cast<FullExpr>(expression)) {
        return {full->getSubExpr()};
    }
    if (const auto *unary = dyn_cast<UnaryOperator>(expression)) {
        switch (unary->getOpcode()) {
        case UO_Plus:
        case UO_Minus:
        case UO_Extension:
        case UO_Real:
            return {unary->getSubExpr()};
        default:
            return {};
        }
    }
    if (const auto *list = dyn_cast<InitListExpr>(expression)) {
        return list->getNumInits() == 1 ? llvm::SmallVector<const Expr *, 2>{list->getInit(0)}
                                        : llvm::SmallVector<const Expr *, 2>{};
    }
    if (const auto *binary = dyn_cast<BinaryOperator>(expression)) {
        return binary->getOpcode() == BO_Comma ? llvm::SmallVector<const Expr *, 2>{binary->getRHS()}
                                               : llvm::SmallVector<const Expr *, 2>{};
    }
    if (const auto *conditional = dyn_cast<ConditionalOperator>(expression)) {
        return {conditional->getTrueExpr(), conditional->getFalseExpr()};
    }
    if (const auto *conditional = dyn_cast<BinaryConditionalOperator>(expression)) {
        return {conditional->getCommon(), conditional->getFalseExpr()};
    }
    if (const auto *opaque = dyn_cast<OpaqueValueExpr>(expression); opaque && opaque->getSourceExpr()) {
        return {opaque->getSourceExpr()};
    }
    return {};
}

bool isFloatingPointMultiplication(const Expr *expression) {
    if (const auto *binary = dyn_cast<BinaryOperator>(expression); binary && binary->getOpcode() == BO_Mul) {
        return binary->getType()->hasFloatingRepresentation();
    }
    return llvm::any_of(operandsThatGiveTheirValue(expression),
                        [](const Expr *operand) { return isFloatingPointMultiplication(operand); });
}

bool isOperandOfAddition(ASTContext &context, const Expr *expression) {
    DynTypedNode node = DynTypedNode::create(*expression);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return true;
        }
        const auto *parent = parents[0].get<Expr>();
        if (parent && llvm::is_contained(operandsThatGiveTheirValue(parent), node.get<Expr>())) {
            node = parents[0];
            continue;
        }
        const auto *binary = dyn_cast_or_null<BinaryOperator>(parent);
        if (!binary) {
            return false;
        }
        auto opcode = binary->getOpcode();
        return opcode == BO_Add || opcode == BO_Sub || opcode == BO_AddAssign || opcode == BO_SubAssign;
    }
}

bool isInConditionThatDecidesAFusion(ASTContext &context, const Expr *expression) {
    DynTypedNode node = DynTypedNode::create(*expression);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1 || !parents[0].get<Expr>()) {
            return false;
        }
        if (const auto *conditional = parents[0].get<AbstractConditionalOperator>()) {
            const Expr *condition = conditional->getCond();
            if (const auto *binary = dyn_cast<BinaryConditionalOperator>(conditional)) {
                condition = binary->getCommon();
            }
            if (node.get<Expr>() == condition &&
                (isFloatingPointMultiplication(conditional->getTrueExpr()) ||
                 isFloatingPointMultiplication(conditional->getFalseExpr())) &&
                isOperandOfAddition(context, conditional)) {
                return true;
            }
        }
        node = parents[0];
    }
}

bool isWriteWhoseResultIsOnlyReadOrDiscarded(ASTContext &context, const Expr *write) {
    if (const auto *unary = dyn_cast<UnaryOperator>(write); unary && unary->isPostfix()) {
        return true;
    }
    DynTypedNode node = DynTypedNode::create(*write);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return false;
        }
        const DynTypedNode parent = parents[0];
        if (parent.get<ParenExpr>()) {
            node = parent;
            continue;
        }
        if (const auto *conversion = parent.get<CastExpr>()) {
            return conversion->getCastKind() == CK_LValueToRValue || conversion->getCastKind() == CK_ToVoid;
        }
        if (const auto *binary = parent.get<BinaryOperator>()) {
            return binary->getOpcode() == BO_Comma && binary->getLHS() == node.get<Stmt>();
        }
        // A statement that holds the expression discards its value, except one that returns it or binds a reference.
        const auto *statement = parent.get<Stmt>();
        return statement && !isa<Expr, ReturnStmt, CoreturnStmt, CXXForRangeStmt, AsmStmt>(statement);
    }
}

bool asksWhatTheCompilerKnowsAboutItsArgument(const CallExpr *call) {
    switch (call->getBuiltinCallee()) {
    case Builtin::BI__builtin_constant_p:
    case Builtin::BI__builtin_object_size:
    case Builtin::BI__builtin_dynamic_object_size:
        return true;
    default:
        return false;
    }
}

bool isInArgumentOfBuiltinThatAsksWhatTheCompilerKnows(ASTContext &context, const Expr *expression) {
    DynTypedNode node = DynTypedNode::create(*expression);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1 || !parents[0].get<Expr>()) {
            return false;
        }
        if (const auto *call = parents[0].get<CallExpr>(); call && asksWhatTheCompilerKnowsAboutItsArgument(call)) {
            return true;
        }
        node = parents[0];
    }
}

const VarDecl *variableInitializedBy(ASTContext &context, const Expr *expression) {
    DynTypedNode node = DynTypedNode::create(*expression);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return nullptr;
        }
        if (const auto *variable = parents[0].get<VarDecl>()) {
            return variable;
        }
        if (!parents[0].get<Expr>()) {
            return nullptr;
        }
        node = parents[0];
    }
}

bool isFoldedByTheCompiler(ASTContext &context, const VarDecl *variable) {
    const auto *initializer = variable->getInit();
    if (!variable->getType().isConstQualified() || !initializer || initializer->isValueDependent()) {
        return false;
    }
    return initializer->isEvaluatable(context) || variable->evaluateValue() != nullptr;
}

namespace {

// The conversion can't represent every value of its source, which list-initialization allows only for a constant whose
// value it can.
bool isNarrowingConversion(ASTContext &context, const ImplicitCastExpr *cast) {
    auto from = cast->getSubExpr()->getType();
    auto to = cast->getType();
    switch (cast->getCastKind()) {
    case CK_IntegralToFloating:
    case CK_FloatingToIntegral:
    case CK_IntegralToBoolean:
    case CK_FloatingToBoolean:
    case CK_PointerToBoolean:
    case CK_MemberPointerToBoolean:
        return true;
    case CK_FloatingCast:
        return context.getFloatingTypeOrder(to, from) < 0;
    case CK_IntegralCast: {
        unsigned fromWidth = context.getIntWidth(from);
        unsigned toWidth = context.getIntWidth(to);
        bool fromSigned = from->isSignedIntegerOrEnumerationType();
        bool toSigned = to->isSignedIntegerOrEnumerationType();
        return fromSigned == toSigned ? toWidth < fromWidth : !(toSigned && toWidth > fromWidth);
    }
    default:
        return false;
    }
}

} // namespace

bool isNarrowedByListInitialization(ASTContext &context, const Expr *expression) {
    // Whether the conversions since the last operation around the expression narrow.
    bool narrows = false;
    DynTypedNode node = DynTypedNode::create(*expression);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1 || !parents[0].get<Expr>()) {
            return false;
        }
        const auto *construction = parents[0].get<CXXConstructExpr>();
        if (parents[0].get<InitListExpr>() || (construction && construction->isListInitialization())) {
            return narrows;
        }
        if (const auto *cast = parents[0].get<ImplicitCastExpr>()) {
            narrows = narrows || isNarrowingConversion(context, cast);
        } else if (!parents[0].get<ParenExpr>()) {
            narrows = false;
        }
        node = parents[0];
    }
}

const FunctionDecl *enclosingFunctionOf(ASTContext &context, const DynTypedNode &start) {
    std::vector<DynTypedNode> pending{start};
    std::set<const void *> seen;
    while (!pending.empty()) {
        auto node = pending.back();
        pending.pop_back();
        if (const auto *function = node.get<FunctionDecl>()) {
            return function;
        }
        for (const auto &parent : context.getParents(node)) {
            pending.push_back(parent);
        }
        if (pending.size() > 64) {
            break;
        }
    }
    return nullptr;
}

bool isInTemplate(ASTContext &context, const DynTypedNode &node) {
    const auto *function = enclosingFunctionOf(context, node);
    if (!function) {
        return false;
    }
    if (function->isTemplated() || function->isTemplateInstantiation()) {
        return true;
    }
    for (const DeclContext *scope = function->getDeclContext(); scope; scope = scope->getParent()) {
        if (const auto *record = dyn_cast<CXXRecordDecl>(scope); record && record->isTemplated()) {
            return true;
        }
    }
    return false;
}

static bool isTypeOfShortCircuit(const BinaryOperator::Opcode opcode) { return opcode == BO_LAnd || opcode == BO_LOr; }

// Climbs from the selected expression to the statement that holds it, collecting what that statement evaluates
// before the expression and refusing where the expression may run zero or several times.
Placement placementOf(ASTContext &context, const Expr *selected) {
    Placement placement;
    auto fail = [&](const char *code, std::string message) {
        if (!placement.refusal) {
            placement.refusal = Refusal{.code = code, .message = std::move(message)};
        }
    };
    DynTypedNode child = DynTypedNode::create(*selected);
    while (!placement.refusal) {
        auto parents = context.getParents(child);
        if (parents.size() != 1) {
            fail(codes::UnsupportedContext, "The expression is in a template or a construct the tool cannot follow.");
            break;
        }
        const DynTypedNode parent = parents[0];
        if (parent.get<CompoundStmt>()) {
            placement.containing = child.get<Stmt>();
            if (!placement.containing) {
                fail(codes::UnsupportedContext, "The expression is not in a statement of a block.");
            } else if (placement.containing == selected) {
                fail(codes::DiscardedExpression, "The selection is a whole statement whose value is discarded.");
            }
            break;
        }
        if (const auto *expression = parent.get<Expr>()) {
            if (isa<LambdaExpr, StmtExpr, UnaryExprOrTypeTraitExpr, CXXNoexceptExpr, CXXTypeidExpr, CXXFoldExpr,
                    RequiresExpr>(expression)) {
                fail(isa<LambdaExpr>(expression) ? codes::UnsupportedContext : codes::UnevaluatedOperand,
                     "The expression is inside a lambda or an unevaluated operand, or a construct that may evaluate "
                     "it another number of times.");
                break;
            }
            const Stmt *childStatement = child.get<Stmt>();
            bool skipSiblings = false;
            if (const auto *binary = dyn_cast<BinaryOperator>(expression)) {
                bool isLeft = binary->getLHS() == childStatement;
                if (isTypeOfShortCircuit(binary->getOpcode()) && !isLeft) {
                    fail(codes::EvaluationCount, "The expression is the right operand of && or ||, so it may not run.");
                    break;
                }
                if (isLeft && (isTypeOfShortCircuit(binary->getOpcode()) || binary->getOpcode() == BO_Comma ||
                               binary->getOpcode() == BO_Shl || binary->getOpcode() == BO_Shr)) {
                    skipSiblings = true;
                }
                if (!isLeft && binary->isAssignmentOp()) {
                    skipSiblings = true;
                }
            } else if (const auto *conditional = dyn_cast<AbstractConditionalOperator>(expression)) {
                if (conditional->getCond() != childStatement) {
                    fail(codes::EvaluationCount, "The expression is in a branch of a conditional expression.");
                    break;
                }
                skipSiblings = true;
            } else if (const auto *call = dyn_cast<CXXOperatorCallExpr>(expression)) {
                auto op = call->getOperator();
                if (call->getNumArgs() == 2 && call->getArg(0) == childStatement &&
                    (op == OO_LessLess || op == OO_GreaterGreater)) {
                    skipSiblings = true;
                }
                if (call->getNumArgs() == 2 && call->getArg(1) == childStatement && call->isAssignmentOp()) {
                    skipSiblings = true;
                }
                if (op == OO_AmpAmp || op == OO_PipePipe) {
                    // Overloaded, so both operands are evaluated, in an unspecified order.
                }
            }
            for (const Stmt *sibling : expression->children()) {
                if (sibling == childStatement || !sibling) {
                    continue;
                }
                const auto *siblingExpression = dyn_cast<Expr>(sibling);
                if (!siblingExpression) {
                    fail(codes::UnsupportedContext, "The expression is in a construct with statements in it.");
                    break;
                }
                if (!skipSiblings) {
                    placement.evaluatedBefore.push_back(siblingExpression);
                }
            }
            child = parent;
            continue;
        }
        if (const auto *variable = parent.get<VarDecl>()) {
            // A constant's initializer is evaluated at compile time, and a variable in it would not be.
            if (variable->isStaticLocal() || variable->isConstexpr() || variable->getType()->isArrayType() ||
                variable->isStaticDataMember() || isa<DecompositionDecl>(variable) ||
                variable->isUsableInConstantExpressions(context)) {
                fail(codes::UnsupportedContext,
                     "The initializer is of a static, constexpr, constant, array or structured binding variable.");
                break;
            }
            child = parent;
            continue;
        }
        if (const auto *declarationStatement = parent.get<DeclStmt>()) {
            for (const Decl *declaration : declarationStatement->decls()) {
                if (declaration == child.get<Decl>()) {
                    break;
                }
                if (const auto *earlier = dyn_cast<VarDecl>(declaration); earlier && earlier->getInit()) {
                    placement.evaluatedBefore.push_back(earlier->getInit());
                }
            }
            child = parent;
            continue;
        }
        if (parent.get<ReturnStmt>()) {
            child = parent;
            continue;
        }
        if (const auto *branch = parent.get<IfStmt>()) {
            if (branch->getCond() != child.get<Stmt>() || branch->getInit() || branch->getConditionVariable() ||
                branch->isConstexpr() || branch->isConsteval()) {
                fail(codes::UnsupportedContext,
                     "The expression is in the body, init statement or declaration of an if, or an else if condition.");
                break;
            }
            child = parent;
            continue;
        }
        if (const auto *selection = parent.get<SwitchStmt>()) {
            if (selection->getCond() != child.get<Stmt>() || selection->getInit() ||
                selection->getConditionVariable()) {
                fail(codes::UnsupportedContext,
                     "The expression is in the body of a switch, or one with an init statement.");
                break;
            }
            child = parent;
            continue;
        }
        fail(codes::EvaluationCount,
             "The expression is in a loop condition, a loop header, a label or a one-line statement body, where a "
             "statement before it would run another number of times or has no place.");
    }
    return placement;
}

std::optional<std::string> whyNameIsTaken(ASTContext &context, const TranslationUnitBindings &unit,
                                          const FunctionDecl *function, const std::string &fileText,
                                          const std::string &name) {
    auto functionRange = fileRangeOf(context, function->getSourceRange());
    if (!functionRange) {
        return "The function is written with a macro.";
    }
    if (mentionsIdentifier(fileText.substr(functionRange->begin, functionRange->end - functionRange->begin), name)) {
        return "The name `" + name + "` is already used in the function.";
    }
    if (unit.macroNames.contains(name)) {
        return "The name `" + name + "` is a macro.";
    }
    auto declarationName = DeclarationName(&context.Idents.get(name));
    for (const DeclContext *scope = function->getDeclContext(); scope; scope = scope->getParent()) {
        if (!scope->lookup(declarationName).empty()) {
            return "The name `" + name + "` is already declared in a scope that sees the function.";
        }
        if (const auto *record = dyn_cast<CXXRecordDecl>(scope); record && record->hasDefinition()) {
            CXXBasePaths paths;
            if (record->lookupInBases(
                    [&](const CXXBaseSpecifier *specifier, CXXBasePath &) {
                        auto *base = specifier->getType()->getAsCXXRecordDecl();
                        return base && !base->lookup(declarationName).empty();
                    },
                    paths)) {
                return "The name `" + name + "` is a member of a base class.";
            }
        }
    }
    return std::nullopt;
}

// How the variable is used where the expression stood, to be sure that an lvalue in its place means the same.
bool contextTreatsValueByValue(ASTContext &context, const Expr *selected, const FunctionDecl *function,
                               bool allowCaseLabel) {
    DynTypedNode node = DynTypedNode::create(*selected);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return false;
        }
        const DynTypedNode parent = parents[0];
        if (const auto *paren = parent.get<ParenExpr>()) {
            node = DynTypedNode::create(*paren);
            continue;
        }
        if (const auto *cast = parent.get<ImplicitCastExpr>()) {
            node = DynTypedNode::create(*cast);
            continue;
        }
        if (const auto *cleanups = parent.get<ExprWithCleanups>()) {
            node = DynTypedNode::create(*cleanups);
            continue;
        }
        if (const auto *explicitCast = parent.get<ExplicitCastExpr>()) {
            return !explicitCast->getTypeAsWritten()->isReferenceType() && !isa<CXXReinterpretCastExpr>(explicitCast);
        }
        if (const auto *call = parent.get<CallExpr>()) {
            const auto *callee = call->getDirectCallee();
            if (!callee || call->getCallee()->IgnoreParenImpCasts() == node.get<Stmt>()) {
                return false;
            }
            for (unsigned index = 0; index < call->getNumArgs(); ++index) {
                if (call->getArg(index) == node.get<Stmt>() ||
                    call->getArg(index)->IgnoreParenImpCasts() == node.get<Stmt>()) {
                    if (isa<CXXOperatorCallExpr>(call) && isa<CXXMethodDecl>(callee)) {
                        // The first argument of a member operator call is the object.
                        if (index == 0) {
                            return false;
                        }
                        --index;
                    }
                    return index >= callee->getNumParams() ? callee->isVariadic()
                                                           : !callee->getParamDecl(index)->getType()->isReferenceType();
                }
            }
            return false;
        }
        if (const auto *construct = parent.get<CXXConstructExpr>()) {
            auto *constructor = construct->getConstructor();
            for (unsigned index = 0; index < construct->getNumArgs(); ++index) {
                if (construct->getArg(index) == node.get<Stmt>() ||
                    construct->getArg(index)->IgnoreParenImpCasts() == node.get<Stmt>()) {
                    return !constructor->getParamDecl(index)->getType()->isReferenceType();
                }
            }
            return false;
        }
        if (const auto *binary = parent.get<BinaryOperator>()) {
            return !binary->isAssignmentOp() || binary->getRHS()->IgnoreParenImpCasts() == node.get<Stmt>() ? true
                                                                                                            : false;
        }
        if (parent.get<CaseStmt>()) {
            return allowCaseLabel;
        }
        if (parent.get<UnaryOperator>() || parent.get<ArraySubscriptExpr>() ||
            parent.get<AbstractConditionalOperator>() || parent.get<IfStmt>() || parent.get<SwitchStmt>()) {
            return true;
        }
        if (parent.get<ReturnStmt>()) {
            return function && !function->getReturnType()->isReferenceType() &&
                   !function->getReturnType()->isUndeducedType();
        }
        if (const auto *variable = parent.get<VarDecl>()) {
            return !variable->getType()->isReferenceType() && !variable->getType()->isUndeducedType() &&
                   !variable->getType()->isDecltypeType();
        }
        return false;
    }
}

static bool macroUsesLineOrCounter(Preprocessor &preprocessor, const IdentifierInfo *name,
                                   std::set<const IdentifierInfo *> &visited) {
    if (!visited.insert(name).second) {
        return false;
    }
    if (name->getName() == "__LINE__" || name->getName() == "__COUNTER__") {
        return true;
    }
    auto *info = preprocessor.getMacroInfo(const_cast<IdentifierInfo *>(name));
    if (!info) {
        return false;
    }
    for (const auto &token : info->tokens()) {
        if (token.is(tok::identifier) || token.getIdentifierInfo()) {
            if (auto *identifier = token.getIdentifierInfo();
                identifier && macroUsesLineOrCounter(preprocessor, identifier, visited)) {
                return true;
            }
        }
    }
    return false;
}

bool textUsesLineOrCounterMacros(Preprocessor &preprocessor, const std::string &text) {
    bool uses = false;
    std::set<const IdentifierInfo *> visited;
    forEachRawIdentifier(text, [&](const RawIdentifier &identifier) {
        auto &info = preprocessor.getIdentifierTable().get(identifier.text);
        if (macroUsesLineOrCounter(preprocessor, &info, visited)) {
            uses = true;
        }
    });
    return uses;
}

} // namespace riktig
