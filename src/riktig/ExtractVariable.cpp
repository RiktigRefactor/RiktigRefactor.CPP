#include "ExtractVariable.h"

#include "FunctionRefactoring.h"
#include "Independence.h"
#include "NameChecks.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "SourceText.h"
#include "Support.h"
#include "Verification.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/CXXInheritance.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

bool isWrapper(const Expr *expression) {
    return isa<ImplicitCastExpr, MaterializeTemporaryExpr, CXXBindTemporaryExpr, ExprWithCleanups, ConstantExpr,
               CXXDefaultArgExpr, CXXDefaultInitExpr>(expression);
}

struct ExpressionFinder : RecursiveASTVisitor<ExpressionFinder> {
    ASTContext *context = nullptr;
    std::string file;
    unsigned begin = 0;
    unsigned end = 0;
    const Expr *found = nullptr;
    bool VisitExpr(Expr *expression) {
        if (found || isWrapper(expression)) {
            return true;
        }
        auto range = fileRangeOf(*context, expression->getSourceRange());
        if (range && range->file == file && range->begin == begin && range->end == end) {
            found = expression;
        }
        return true;
    }
};

} // namespace

static RefactoringResult extractVariableAnalyzedInOneTranslationUnit(const Workspace &workspace,
                                                                     const ExtractVariableRequest &request) {
    auto refuse = [&](RefusalReason reason) { return RefactoringResult::refused(workspace.root(), std::move(reason)); };
    if (!request.naive) {
        if (!isValidIdentifier(request.newName) || isCppKeyword(request.newName) ||
            isReservedIdentifier(request.newName)) {
            return refuse(makeRefusal(codes::InvalidIdentifier,
                                      "The new name is not an identifier, is a keyword, or is reserved."));
        }
    }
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
    auto from = offsetOfPosition(text, request.from);
    auto to = offsetOfPosition(text, request.to);
    if (!from || !to || *from >= *to) {
        return refuse(makeRefusal(codes::InvalidLocation, "The selection is not a range in the file."));
    }
    unsigned start = *from;
    unsigned end = *to;
    while (start < end && isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    while (end > start && isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    auto here = [&](unsigned offset, unsigned length = 0) {
        return rangeOf(workspace, FileOffset{.file = file, .offset = offset}, length);
    };

    TranslationUnitBindings *unit = nullptr;
    const Expr *selected = nullptr;
    for (auto &each : loaded.units) {
        if (!unitCovers(each, file)) {
            continue;
        }
        ExpressionFinder finder;
        finder.context = &each.unit->getASTContext();
        finder.file = file;
        finder.begin = start;
        finder.end = end;
        finder.TraverseDecl(finder.context->getTranslationUnitDecl());
        if (finder.found) {
            unit = &each;
            selected = finder.found;
            break;
        }
    }
    if (!selected) {
        return refuse(makeRefusal(codes::InvalidSelection,
                                  "The selection is not exactly one complete expression written outside macros.",
                                  here(start, end - start), "Select a complete expression."));
    }
    ASTContext &context = unit->unit->getASTContext();
    auto problem = [&](const char *code, std::string message) {
        return refuse(makeRefusal(code, std::move(message), here(start, end - start)));
    };
    std::string selectedText = text.substr(start, end - start);
    const FunctionDecl *function = enclosingFunctionOf(context, DynTypedNode::create(*selected));
    auto placement = placementOf(context, selected);

    if (!request.naive) {
        if (!function || !function->hasBody()) {
            return problem(codes::UnsupportedContext, "The expression is not in a function body.");
        }
        if (isInTemplate(context, DynTypedNode::create(*selected))) {
            return problem(codes::TemplateInvolved, "The expression is in a template.");
        }
        if (placement.refusal) {
            return problem(placement.refusal->code, placement.refusal->message);
        }
        if (isInArgumentOfBuiltinThatAsksWhatTheCompilerKnows(context, selected)) {
            return problem(codes::UnsupportedContext,
                           "The expression is in an argument of `__builtin_constant_p` or an object-size builtin, "
                           "which answers what the compiler can prove about it there; it can prove less about a "
                           "variable.");
        }
        if (isInConditionThatDecidesAFusion(context, selected)) {
            return problem(codes::UnsupportedContext,
                           "The expression is in the condition of a conditional expression whose floating-point "
                           "multiplication the addition or subtraction around it can fuse with, rounded once, when "
                           "the compiler works out the condition; it does not work out a variable.");
        }
        if (const auto *initialized = variableInitializedBy(context, selected);
            initialized && isFoldedByTheCompiler(context, initialized)) {
            return problem(codes::UnsupportedContext,
                           "The expression initializes `" + initialized->getNameAsString() +
                               "`, whose type is const and whose value the compiler can work out, so it uses it as a "
                               "constant, as in an array bound or `__builtin_constant_p`; it can't work out a "
                               "variable that is not const.");
        }
        if (hasPreprocessorDirective(selectedText)) {
            return problem(codes::PreprocessorRegion, "The selection contains a preprocessor directive.");
        }
        if (!selected->isPRValue() || !selected->getType()->isScalarType() || selected->getType()->isUndeducedType()) {
            return problem(codes::TargetTypedExpression,
                           "Only a scalar prvalue (a number, enumerator or pointer) is supported: a variable would "
                           "turn a temporary or an lvalue into something else.");
        }
        if (const auto *integer = dyn_cast<IntegerLiteral>(withoutImplicit(selected));
            integer && integer->getValue() == 0) {
            return problem(codes::TargetTypedExpression, "The literal 0 may be a null pointer constant.");
        }
        if (isa<CharacterLiteral>(withoutImplicit(selected)) &&
            cast<CharacterLiteral>(withoutImplicit(selected))->getValue() == 0) {
            return problem(codes::TargetTypedExpression,
                           "The literal '\\0' may be a null pointer constant in old code.");
        }
        if (!contextTreatsValueByValue(context, selected, function, false)) {
            return problem(codes::TargetTypedExpression,
                           "The expression is used where a variable would change overload resolution, value category "
                           "or deduction (a reference parameter, a template argument, a return by reference).");
        }
        if (isFloatingPointMultiplication(selected) && isOperandOfAddition(context, selected)) {
            return problem(codes::UnsupportedContext,
                           "The expression is a floating-point multiplication that the addition or subtraction around "
                           "it can fuse with into one operation, rounded once; a variable rounds the product before "
                           "it is added.");
        }
        IndependenceAnalysis independence(context, function);
        for (const Expr *earlier : placement.evaluatedBefore) {
            if (!independence.areIndependent(earlier, selected)) {
                return problem(codes::EvaluationOrder,
                               "Something the statement evaluates before the expression may depend on it, and the "
                               "tool cannot show they are independent.");
            }
        }
        // The name must not be spelled anywhere in the function, and no declaration of it may be visible.
        auto functionRange = fileRangeOf(context, function->getSourceRange());
        if (!functionRange || functionRange->file != file) {
            return problem(codes::MacroInvolved, "The function is written with a macro.");
        }
        if (mentionsIdentifier(text.substr(functionRange->begin, functionRange->end - functionRange->begin),
                               request.newName)) {
            return problem(codes::NameCollision, "The name `" + request.newName + "` is already used in the function.");
        }
        if (unit->macroNames.contains(request.newName)) {
            return problem(codes::MacroInvolved, "The name `" + request.newName + "` is a macro.");
        }
        auto declarationName = DeclarationName(&context.Idents.get(request.newName));
        for (const DeclContext *scope = function->getDeclContext(); scope; scope = scope->getParent()) {
            if (!scope->lookup(declarationName).empty()) {
                return problem(codes::NameCollision, "The name `" + request.newName +
                                                         "` is already declared in a scope that sees the function.");
            }
            if (const auto *record = dyn_cast<CXXRecordDecl>(scope); record && record->hasDefinition()) {
                CXXBasePaths paths;
                if (record->lookupInBases(
                        [&](const CXXBaseSpecifier *specifier, CXXBasePath &) {
                            auto *base = specifier->getType()->getAsCXXRecordDecl();
                            return base && !base->lookup(declarationName).empty();
                        },
                        paths)) {
                    return problem(codes::NameCollision,
                                   "The name `" + request.newName + "` is a member of a base class.");
                }
            }
        }
    }
    if (!placement.containing) {
        return problem(codes::UnsupportedContext, "No statement of a block holds the expression.");
    }
    auto statementRange = fileRangeOf(context, placement.containing->getSourceRange());
    if (!statementRange || statementRange->file != file) {
        return problem(codes::MacroInvolved, "The statement is written with a macro.");
    }
    auto indentation = indentationIfFirstOnLine(text, statementRange->begin);
    if (!indentation) {
        return problem(codes::UnsupportedContext, "The statement shares its line with an earlier one.");
    }
    std::string newline = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::string declarationPrefix = "auto " + request.newName + " = ";
    std::string declaration = *indentation + declarationPrefix + selectedText + ";" + newline + *indentation;
    unsigned lineStart = startOfLine(text, statementRange->begin);

    EditMap edits;
    edits.add(file,
              Replacement{.offset = lineStart, .length = statementRange->begin - lineStart, .newText = declaration});
    edits.add(file, Replacement{.offset = start, .length = end - start, .newText = request.newName});
    auto compileProblem = verifyCompiles(workspace, edits, "extracting the variable");
    if (compileProblem) {
        return refuse(*compileProblem);
    }
    if (!request.naive) {
        // Every name in the selection must still bind to what it bound to; the variable is the only new binding.
        auto overlay = applyEdits(workspace, edits);
        auto parsedAfter = parse(workspace, overlay);
        auto after = collectBindings(workspace, parsedAfter);
        unsigned declarationStart = edits.mapOffset(file, lineStart);
        unsigned declarationNameStart = declarationStart + indentation->size() + 5;
        unsigned selectionInDeclaration = declarationStart + indentation->size() + declarationPrefix.size();
        unsigned declarationEnd = selectionInDeclaration;
        unsigned replacedStart = edits.mapOffset(file, start);
        BindingExpectations expectations;
        expectations.relocate = [&](const FileOffset &before) -> std::optional<FileOffset> {
            if (before.file == file && start <= before.offset && before.offset < end) {
                return FileOffset{.file = file, .offset = selectionInDeclaration + (before.offset - start)};
            }
            return std::nullopt;
        };
        expectations.isNew = [&](const BindingKey &key) {
            if (key.location.file != file) {
                return false;
            }
            auto offset = key.location.offset;
            return (declarationStart <= offset && offset < declarationEnd) || offset == replacedStart ||
                   offset == declarationNameStart;
        };
        expectations.isExpectedNew = [&](const BindingKey &key, const std::set<DeclIdentity> &identities) {
            return key.location.file == file && key.location.offset == replacedStart && identities.size() == 1 &&
                   identities.begin()->location.file == file &&
                   identities.begin()->location.offset == declarationNameStart;
        };
        if (auto difference = compareBindings(loaded.units, after, edits, expectations)) {
            return refuse(makeRefusal(
                codes::BindingWouldChange,
                "After extracting the variable, a reference would bind differently: " + difference->description + ".",
                rangeOf(workspace, edits.unmap(difference->location))));
        }
    }
    return RefactoringResult::success(workspace.root(), protocolEdits(workspace, edits));
}

RefactoringResult extractVariable(const Workspace &workspace, const ExtractVariableRequest &request) {
    if (request.naive) {
        return extractVariableAnalyzedInOneTranslationUnit(workspace, request);
    }
    return sameInEveryTranslationUnit(workspace, request.file, [&](const Workspace &each) {
        return extractVariableAnalyzedInOneTranslationUnit(each, request);
    });
}

} // namespace riktig
