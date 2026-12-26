#include "ExtractIife.h"

#include "RefusalCodes.h"
#include "Verification.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Basic/PartialDiagnostic.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Lex/Lexer.h"

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

// The last token before the offset, past comments, is `[`, which a lambda's `[` would follow as `[[`, the start of
// an attribute.
bool followsLeftSquareBracket(const std::string &text, unsigned offset, const LangOptions &options) {
    std::string prefix = text.substr(0, offset);
    Lexer lexer(SourceLocation::getFromRawEncoding(1), options, prefix.c_str(), prefix.c_str(),
                prefix.c_str() + prefix.size());
    lexer.SetCommentRetentionState(false);
    bool lastIsLeftSquareBracket = false;
    Token token;
    while (true) {
        lexer.LexFromRawLexer(token);
        if (token.is(tok::eof)) {
            return lastIsLeftSquareBracket;
        }
        lastIsLeftSquareBracket = token.is(tok::l_square);
    }
}

} // namespace

IifePlanner::IifePlanner(const Workspace &workspace, const ExtractIifeRequest &request)
    : SelectionAnalysis(workspace, request.file, request.from, request.to, "lambda") {}

void IifePlanner::checkResultType() {
    if (const auto *record = expression_ ? expression_->getType()->getAsCXXRecordDecl() : nullptr;
        record && record->isLambda()) {
        breakPrecondition(codes::TypeNotNameable,
                          "The selection is a lambda expression; the lambda call would return a copy of it, which has "
                          "another closure type.",
                          expression_->getBeginLoc());
    }
    if (!context_->getLangOpts().CPlusPlus11) {
        breakPrecondition(codes::UnsupportedContext, "The code is compiled as C++ before C++11, which has no lambdas.");
    } else if (expression_ && !expression_->isPRValue() && !context_->getLangOpts().CPlusPlus14) {
        breakPrecondition(codes::TypeNotNameable,
                          "The lambda would return `decltype(auto)`, which needs C++14, and the code is compiled as "
                          "C++11.");
    }
}

void IifePlanner::checkConstantEvaluation() {
    if (!context_->getLangOpts().CPlusPlus17) {
        if (enclosingFunction_ && enclosingFunction_->isConstexpr()) {
            breakPrecondition(codes::ConstantEvaluation,
                              "The selection is in a constexpr function, and before C++17 no lambda is evaluated at "
                              "compile time.");
        }
        if (const auto *variable = constantInitializedByTheSelection()) {
            breakPrecondition(codes::UnsupportedContext,
                              "The selection initializes `" + variable->getNameAsString() +
                                  "`, which is a constant; it would stop being one, because no lambda is constexpr "
                                  "before C++17.",
                              variable->getLocation());
        }
        return;
    }
    if (!enclosingFunction_ || !enclosingFunction_->isConstexpr()) {
        return;
    }
    auto evaluation = constantEvaluationOfTheSelection(Surroundings::Lambda);
    mustBeConstexpr_ = evaluation != ConstantEvaluation::Impossible;
    if (evaluation == ConstantEvaluation::PossibleButCompilersMayDisagree) {
        breakPrecondition(codes::ConstantEvaluation,
                          "The selection could be evaluated at compile time where it is, and some compilers would see "
                          "that the lambda never is a constant, and make it a lambda that is not constexpr.");
    }
}

std::optional<RefusalReason> IifePlanner::writeEdits() {
    parenthesized_ = expression_ && followsLeftSquareBracket(text_, start_, context_->getLangOpts());
    std::string header = parenthesized_ ? "([" : callIsReturned() ? "return [" : "[";
    lambdaOffsetInHeader_ = header.size() - 1;
    if (needsThis_) {
        header += "this";
    }
    header += "](";
    for (size_t index = 0; index < parameters_.size(); ++index) {
        if (index > 0) {
            header += ", ";
        }
        auto &parameter = parameters_[index];
        auto nameAt = parameter.declaration.rfind(parameter.variable->getName().str());
        parameter.nameOffsetInHeader = header.size() + nameAt;
        header += parameter.declaration;
    }
    header += ')';
    std::string arguments;
    for (const auto *variable : passedVariables_) {
        arguments += (arguments.empty() ? "" : ", ") + variable->getNameAsString();
    }
    std::string footer;
    if (expression_) {
        if (expression_->isPRValue()) {
            header += " { return ";
            footer = "; }(" + arguments + ")";
        } else {
            header += " -> decltype(auto) { return (";
            footer = "); }(" + arguments + ")";
        }
        if (parenthesized_) {
            footer += ')';
        }
    } else {
        auto lineStart = llvm::StringRef(text_).substr(0, start_).rfind('\n') + 1;
        auto indentation = text_.substr(lineStart, start_ - lineStart);
        if (llvm::StringRef(indentation).find_first_not_of(" \t") != llvm::StringRef::npos) {
            return makeRefusal(codes::InvalidSelection, "The selected statements must start their line.",
                               rangeOf(workspace_, FileOffset{.file = file_, .offset = start_}));
        }
        std::string indentUnit = llvm::StringRef(indentation).contains('\t') ? "\t" : "    ";
        header += (returnsFromTheEnclosingFunction() ? " -> " + returnedTypeAsWritten_ : "") + " {\n" + indentation +
                  indentUnit;
        for (unsigned offset = start_; offset < end_; ++offset) {
            if (text_[offset] == '\n' && offset + 1 < end_ && text_[offset + 1] != '\n') {
                edits_.add(file_, Replacement{.offset = offset + 1, .length = 0, .newText = indentUnit});
            }
        }
        footer = "\n" + indentation + "}(" + arguments + ");";
    }
    headerLength_ = header.size();
    footerLength_ = footer.size();
    edits_.add(file_, Replacement{.offset = start_, .length = 0, .newText = header});
    edits_.add(file_, Replacement{.offset = end_, .length = 0, .newText = footer});
    return std::nullopt;
}

std::optional<RefusalReason> IifePlanner::verify() {
    auto selected = rangeOf(workspace_, FileOffset{.file = file_, .offset = start_}, end_ - start_);
    auto overlay = applyEdits(workspace_, edits_);
    auto parsedAfter = parse(workspace_, overlay);
    auto failed = [&](const std::string &message) {
        return makeRefusal(codes::InternalVerificationFailed,
                           "The tool's check of its own result failed, which is a bug in the tool; please report it. " +
                               message,
                           selected);
    };
    if (!parsedAfter.parsedEveryTranslationUnit || !parsedAfter.errors.empty()) {
        return failed("The result does not compile: " + (parsedAfter.errors.empty()
                                                             ? std::string("a translation unit could not be parsed")
                                                             : parsedAfter.errors[0]));
    }
    auto after = collectBindings(workspace_, parsedAfter);
    unsigned headerBegin = start_;
    unsigned headerEnd = edits_.mapOffset(file_, start_);
    unsigned footerEnd = edits_.mapOffset(file_, end_);
    unsigned footerBegin = footerEnd - footerLength_;
    std::map<DeclIdentity, DeclIdentity> parameterOf;
    for (const auto &parameter : parameters_) {
        parameterOf[identityOf(parameter.variable)] = DeclIdentity{
            .location = FileOffset{.file = file_, .offset = headerBegin + parameter.nameOffsetInHeader},
            .tag = "ParmVar",
        };
    }
    BindingExpectations expectations;
    expectations.substitute = [&](const BindingKey &key, const DeclIdentity &identity) -> std::optional<DeclIdentity> {
        if (key.location.file != file_ || key.location.offset < start_ || key.location.offset >= end_) {
            return std::nullopt;
        }
        if (auto found = parameterOf.find(identity); found != parameterOf.end()) {
            return found->second;
        }
        if (auto copy = copyInsteadOfMove(key, identity)) {
            return moved(edits_, *copy);
        }
        return std::nullopt;
    };
    expectations.isNew = [&](const BindingKey &key) {
        if (key.location.file != file_) {
            return false;
        }
        auto offset = key.location.offset;
        return (headerBegin <= offset && offset < headerEnd) || (footerBegin <= offset && offset < footerEnd);
    };
    expectations.mayDisappear = [&](const BindingKey &key) { return isInMoveConstructorNoLongerUsed(edits_, key); };
    if (auto difference = compareBindings(translationUnits_, after, edits_, expectations)) {
        return failed("A reference would bind differently: " + difference->description + ".");
    }
    for (auto &unit : after) {
        if (unit.contextIndex != unit_->contextIndex) {
            continue;
        }
        struct CallFinder : RecursiveASTVisitor<CallFinder> {
            const SourceManager *sourceManager;
            std::string file;
            unsigned offset;
            const CXXOperatorCallExpr *call = nullptr;
            bool VisitCXXOperatorCallExpr(CXXOperatorCallExpr *expression) {
                auto begin = fileOffsetOf(*sourceManager, expression->getBeginLoc());
                if (!call && begin && begin->file == file && begin->offset == offset &&
                    isa<LambdaExpr>(expression->getArg(0)->IgnoreImplicit())) {
                    call = expression;
                }
                return true;
            }
        } finder;
        finder.sourceManager = &unit.unit->getSourceManager();
        finder.file = file_;
        finder.offset = headerBegin + lambdaOffsetInHeader_;
        finder.TraverseDecl(unit.unit->getASTContext().getTranslationUnitDecl());
        if (!finder.call) {
            return failed("The new lambda call was not found.");
        }
        const auto *callOperator = finder.call->getDirectCallee();
        if (auto problem = problemWithParameterTypes(callOperator)) {
            return failed(*problem);
        }
        // A compiler makes a lambda constexpr only when it sees nothing in it that never is a constant.
        llvm::SmallVector<PartialDiagnosticAt, 4> notes;
        if (mustBeConstexpr_ && (!callOperator->isConstexpr() || !Expr::isPotentialConstantExpr(callOperator, notes)) &&
            !alwaysUsesAMutableGlobalVariable(workspace_, callOperator)) {
            return makeRefusal(codes::ConstantEvaluation,
                               "The selection could be evaluated at compile time where it is, and the lambda "
                               "could not, because compilers may find that it is not constexpr.",
                               selected);
        }
        if (auto refusal = verifyEndOfTheEnclosingFunction(unit.unit->getASTContext(), finder.call)) {
            return refusal;
        }
        if (returnsFromTheEnclosingFunction()) {
            if (auto refusal = verifyReturns(finder.call->getDirectCallee())) {
                return refusal;
            }
            continue;
        }
        if (!expression_) {
            continue;
        }
        auto beforeType = expression_->getType().getCanonicalType().getAsString();
        auto afterType = finder.call->getType().getCanonicalType().getAsString();
        if (beforeType != afterType || expression_->getValueKind() != finder.call->getValueKind()) {
            return failed("The lambda call's type or value category (" + afterType +
                          ") differs from the expression's (" + beforeType + ").");
        }
    }
    if (auto variable = variableThatLostItsConstantInitialization(translationUnits_, after)) {
        return makeRefusal(codes::ConstantEvaluation,
                           "`" + *variable + "` is initialized at compile time, and would be initialized at run time.",
                           selected);
    }
    return std::nullopt;
}

RefactoringResult extractIife(const Workspace &workspace, const ExtractIifeRequest &request) {
    if (!request.experimental) {
        return RefactoringResult::refused(workspace.root(), experimentalRefusal());
    }
    auto refuse = [&](RefusalReason reason) { return RefactoringResult::refused(workspace.root(), std::move(reason)); };
    IifePlanner planner(workspace, request);
    if (auto refusal = planner.parseAndCollect()) {
        return refuse(*refusal);
    }
    if (auto refusal = planner.analyzeSelection()) {
        return refuse(*refusal);
    }
    planner.checkResultType();
    planner.checkConstantEvaluation();
    if (planner.firstBrokenPrecondition()) {
        return refuse(*planner.firstBrokenPrecondition());
    }
    if (auto refusal = planner.writeEdits()) {
        return refuse(*refusal);
    }
    if (auto refusal = planner.verify()) {
        return refuse(*refusal);
    }
    return successWith(workspace, planner.edits());
}

} // namespace riktig
