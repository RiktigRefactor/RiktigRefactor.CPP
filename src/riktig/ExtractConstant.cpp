#include "ExtractConstant.h"

#include "FunctionRefactoring.h"
#include "NameChecks.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "SourceText.h"
#include "Support.h"
#include "Verification.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/PrettyPrinter.h"
#include "clang/AST/RecursiveASTVisitor.h"

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

struct LiteralFinder : RecursiveASTVisitor<LiteralFinder> {
    ASTContext *context = nullptr;
    std::string file;
    unsigned begin = 0;
    unsigned end = 0;
    const Expr *found = nullptr;
    bool VisitExpr(Expr *expression) {
        if (found || isa<ImplicitCastExpr, ConstantExpr, CXXDefaultArgExpr, MaterializeTemporaryExpr,
                         CXXBindTemporaryExpr, ExprWithCleanups>(expression)) {
            return true;
        }
        auto range = fileRangeOf(*context, expression->getSourceRange());
        if (range && range->file == file && range->begin == begin && range->end == end) {
            found = expression;
        }
        return true;
    }
};

// A number, character, boolean or string literal, with an optional sign on a number.
bool isImmutableLiteral(const Expr *expression) {
    if (const auto *unary = dyn_cast<UnaryOperator>(expression)) {
        auto *operand = unary->getSubExpr()->IgnoreParens();
        return (unary->getOpcode() == UO_Minus || unary->getOpcode() == UO_Plus) &&
               isa<IntegerLiteral, FloatingLiteral>(operand);
    }
    return isa<IntegerLiteral, FloatingLiteral, CharacterLiteral, CXXBoolLiteralExpr, StringLiteral>(expression);
}

// The literal converts to a null pointer. A constant holding 0 is not a null pointer constant in standard C++, so a
// conforming compiler rejects the constant there, even where this one accepts it, as clang does when it emulates MSVC.
bool isConvertedToNullPointer(ASTContext &context, const Expr *literal) {
    DynTypedNode node = DynTypedNode::create(*literal);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.size() != 1) {
            return false;
        }
        const auto *parent = parents[0].get<Expr>();
        if (isa_and_nonnull<ParenExpr>(parent)) {
            node = parents[0];
            continue;
        }
        const auto *cast = dyn_cast_or_null<ImplicitCastExpr>(parent);
        return cast && (cast->getCastKind() == CK_NullToPointer || cast->getCastKind() == CK_NullToMemberPointer);
    }
}

// The outermost declaration, directly in a namespace or the translation unit, that holds the function.
const Decl *topLevelDeclarationHolding(const FunctionDecl *function) {
    const Decl *declaration = function;
    while (true) {
        const DeclContext *context = declaration->getLexicalDeclContext();
        if (context->isTranslationUnit() || context->isNamespace()) {
            return declaration;
        }
        if (context->isExternCContext() || isa<LinkageSpecDecl>(context)) {
            return nullptr;
        }
        declaration = cast<Decl>(context);
    }
}

} // namespace

static RefactoringResult extractConstantAnalyzedInOneTranslationUnit(const Workspace &workspace,
                                                                     const ExtractConstantRequest &request) {
    auto refuse = [&](RefusalReason reason) { return RefactoringResult::refused(workspace.root(), std::move(reason)); };
    if (!request.naive &&
        (!isValidIdentifier(request.name) || isCppKeyword(request.name) || isReservedIdentifier(request.name))) {
        return refuse(
            makeRefusal(codes::InvalidIdentifier, "The name is not an identifier, is a keyword, or is reserved."));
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
    const Expr *literal = nullptr;
    for (auto &each : loaded.units) {
        if (!unitCovers(each, file)) {
            continue;
        }
        LiteralFinder finder;
        finder.context = &each.unit->getASTContext();
        finder.file = file;
        finder.begin = start;
        finder.end = end;
        finder.TraverseDecl(finder.context->getTranslationUnitDecl());
        if (finder.found) {
            unit = &each;
            literal = finder.found;
            break;
        }
    }
    if (!literal) {
        return refuse(makeRefusal(codes::InvalidSelection,
                                  "The selection is not exactly one expression written outside macros.",
                                  here(start, end - start), "Select a literal."));
    }
    ASTContext &context = unit->unit->getASTContext();
    auto problem = [&](const char *code, std::string message) {
        return refuse(makeRefusal(code, std::move(message), here(start, end - start)));
    };
    if (!request.naive && !isImmutableLiteral(literal)) {
        return problem(codes::NotALiteral,
                       "The selection is not a number, character, boolean or string literal; mutable and "
                       "aggregate literals are not supported.");
    }
    const FunctionDecl *function = enclosingFunctionOf(context, DynTypedNode::create(*literal));
    if (!function || !function->hasBody()) {
        return problem(codes::UnsupportedContext,
                       "Only a literal inside a function body is supported, not one in a global initializer, default "
                       "argument, member initializer or type.");
    }
    if (!request.naive) {
        if (isInTemplate(context, DynTypedNode::create(*literal))) {
            return problem(codes::TemplateInvolved, "The literal is in a template.");
        }
        if (!contextTreatsValueByValue(context, literal, function, true)) {
            return problem(codes::TargetTypedExpression,
                           "The literal is used where a constant would change overload resolution, deduction, or the "
                           "type of something (a reference parameter, sizeof, an array bound, a template argument).");
        }
        if (isConvertedToNullPointer(context, literal)) {
            return problem(codes::TargetTypedExpression,
                           "The literal is a null pointer constant here, and a constant holding it is not one.");
        }
        if (const auto *string = dyn_cast<StringLiteral>(literal); string && !string->isOrdinary() &&
                                                                   !string->isUTF8() && !string->isWide() &&
                                                                   !string->isUTF16() && !string->isUTF32()) {
            return problem(codes::NotALiteral, "This kind of string literal is not supported.");
        }
    }
    const auto *holder = topLevelDeclarationHolding(function);
    if (!holder) {
        return problem(codes::UnsupportedContext, "The function is in a linkage specification.");
    }
    auto holderRange = fileRangeOf(context, holder->getSourceRange());
    if (!holderRange || holderRange->file != file) {
        return problem(codes::MacroInvolved,
                       "The declaration holding the literal is written with a macro, or in another file.");
    }
    unsigned insertAt = startOfLine(text, holderRange->begin);
    if (!request.naive) {
        if (!indentationIfFirstOnLine(text, holderRange->begin)) {
            return problem(codes::UnsupportedContext,
                           "The declaration holding the literal shares its line with another.");
        }
        // A comment right above the declaration would then seem to describe the constant.
        if (insertAt > 0) {
            auto previousLineEnd = insertAt - 1;
            auto previousLineStart = startOfLine(text, previousLineEnd);
            auto previous = llvm::StringRef(text).slice(previousLineStart, previousLineEnd).trim();
            if (previous.starts_with("//") || previous.ends_with("*/") || previous.starts_with("[[")) {
                return problem(codes::UnsupportedContext,
                               "A comment or attribute right above the declaration would move away from it.");
            }
        }
        // No workspace file may spell the name anywhere, and no macro or declaration may have it.
        std::set<std::string> workspaceFiles;
        for (const auto &each : loaded.units) {
            workspaceFiles.insert(each.workspaceFiles.begin(), each.workspaceFiles.end());
        }
        for (const auto &workspaceFile : workspaceFiles) {
            auto other = workspace.read(workspaceFile);
            if (!other) {
                llvm::consumeError(other.takeError());
                continue;
            }
            if (mentionsIdentifier(*other, request.name)) {
                return problem(codes::NameCollision, "The name `" + request.name + "` is already used in " +
                                                         workspace.displayPath(workspaceFile) + ".");
            }
        }
        for (auto &each : loaded.units) {
            if (each.macroNames.contains(request.name)) {
                return problem(codes::MacroInvolved, "The name `" + request.name + "` is a macro.");
            }
        }
        auto declarationName = DeclarationName(&context.Idents.get(request.name));
        const DeclContext *scope = holder->getLexicalDeclContext();
        for (; scope; scope = scope->getParent()) {
            if (!scope->lookup(declarationName).empty()) {
                return problem(codes::NameCollision,
                               "The name `" + request.name + "` is already declared where the constant would be.");
            }
        }
    }

    // The constant's type and spelling.
    PrintingPolicy policy(context.getLangOpts());
    std::string declaration;
    std::string literalText = text.substr(start, end - start);
    bool header = file != unit->mainFile;
    std::string prefix = header ? "inline constexpr " : "constexpr ";
    if (const auto *string = dyn_cast<StringLiteral>(literal)) {
        std::string elementType =
            string->getType()->getAsArrayTypeUnsafe()->getElementType().getUnqualifiedType().getAsString(policy);
        declaration = prefix + elementType + " " + request.name + "[] = " + literalText + ";";
    } else {
        declaration = prefix + literal->getType().getUnqualifiedType().getAsString(policy) + " " + request.name +
                      " = " + literalText + ";";
    }
    std::string newline = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::string inserted = declaration + newline + newline;
    EditMap edits;
    edits.add(file, Replacement{.offset = insertAt, .length = 0, .newText = inserted});
    edits.add(file, Replacement{.offset = start, .length = end - start, .newText = request.name});
    if (auto refusal = verifyCompiles(workspace, edits, "extracting the constant")) {
        return refuse(*refusal);
    }
    if (!request.naive) {
        auto overlay = applyEdits(workspace, edits);
        auto parsedAfter = parse(workspace, overlay);
        auto after = collectBindings(workspace, parsedAfter);
        unsigned replacedStart = edits.mapOffset(file, start);
        unsigned insertedEnd = insertAt + inserted.size();
        BindingExpectations expectations;
        expectations.isNew = [&](const BindingKey &key) {
            if (key.location.file != file) {
                return false;
            }
            auto offset = key.location.offset;
            return (insertAt <= offset && offset < insertedEnd) || offset == replacedStart;
        };
        if (auto difference = compareBindings(loaded.units, after, edits, expectations)) {
            return refuse(makeRefusal(
                codes::BindingWouldChange,
                "After extracting the constant, a reference would bind differently: " + difference->description + ".",
                rangeOf(workspace, edits.unmap(difference->location))));
        }
    }
    return RefactoringResult::success(workspace.root(), protocolEdits(workspace, edits));
}

RefactoringResult extractConstant(const Workspace &workspace, const ExtractConstantRequest &request) {
    if (request.naive) {
        return extractConstantAnalyzedInOneTranslationUnit(workspace, request);
    }
    return sameInEveryTranslationUnit(workspace, request.file, [&](const Workspace &each) {
        return extractConstantAnalyzedInOneTranslationUnit(each, request);
    });
}

} // namespace riktig
