#include "CommentedDeclaration.h"

#include "SourceTokens.h"
#include "WholeComments.h"

#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Lex/Lexer.h"
#include "llvm/ADT/STLExtras.h"

#include <set>

namespace riktig {

using namespace clang;

namespace {

bool isNamedOutsideFunctions(const NamedDecl *declaration) {
    const auto *context = declaration->getDeclContext();
    const auto *record = dyn_cast<CXXRecordDecl>(declaration);
    const auto *function = dyn_cast<FunctionDecl>(declaration);
    return !declaration->isImplicit() && !context->isFunctionOrMethod() && !(record && record->isLambda()) &&
           !(function && function->isTemplateInstantiation()) && !isa<ParmVarDecl, UsingDirectiveDecl>(declaration) &&
           !isa<TemplateTypeParmDecl, NonTypeTemplateParmDecl, TemplateTemplateParmDecl>(declaration) &&
           !declaration->getDeclName().isEmpty();
}

// Finds the declarations that start at one of the places, and the innermost one around another place.
class DeclarationFinder : public RecursiveASTVisitor<DeclarationFinder> {
  public:
    DeclarationFinder(const ASTContext &context, FileOffset place, std::set<unsigned> startsBelow)
        : sources_(context.getSourceManager()), place_(std::move(place)), startsBelow_(std::move(startsBelow)) {}

    bool VisitNamedDecl(NamedDecl *declaration) {
        if (!isNamedOutsideFunctions(declaration)) {
            return true;
        }
        auto begin = fileOffsetOf(sources_, sources_.getExpansionLoc(declaration->getBeginLoc()));
        auto end = fileOffsetOf(sources_, sources_.getExpansionLoc(declaration->getEndLoc()));
        if (!begin || !end || begin->file != place_.file || end->file != place_.file) {
            return true;
        }
        if (!below && startsBelow_.contains(begin->offset)) {
            below = declaration;
        }
        // One inside another is visited after it.
        if (begin->offset <= place_.offset && place_.offset <= end->offset) {
            around = declaration;
        }
        return true;
    }

    const NamedDecl *below = nullptr;
    const NamedDecl *around = nullptr;

  private:
    const SourceManager &sources_;
    FileOffset place_;
    std::set<unsigned> startsBelow_;
};

// Where a declaration on the line below the comment can start: at its first token, or after the attributes there,
// which clang does not count as a part of every declaration, and after `extern "C"`.
std::set<unsigned> startsBelow(const SourceLines &lines, const std::vector<SourceToken> &tokens,
                               const WholeComment &comment) {
    bool isAloneOnItsLines = lines.isBlank(lines.start(comment.firstLine), comment.begin) &&
                             lines.isBlank(comment.end, lines.end(comment.lastLine));
    if (!isAloneOnItsLines || comment.lastLine == lines.last()) {
        return {};
    }
    std::vector<SourceToken> code;
    llvm::copy_if(tokens, std::back_inserter(code),
                  [&](const SourceToken &token) { return !token.isComment && token.begin >= comment.end; });
    if (code.empty() || lines.at(code.front().begin) != comment.lastLine + 1 || code.front().isInDirective) {
        return {};
    }
    auto textAt = [&](size_t index) {
        return index < code.size() ? lines.text().slice(code[index].begin, code[index].end) : llvm::StringRef();
    };
    std::set<unsigned> starts;
    size_t index = 0;
    while (index < code.size()) {
        starts.insert(code[index].begin);
        bool isBracketed = textAt(index) == "[" && textAt(index + 1) == "[";
        bool isCalled = llvm::is_contained({"__attribute__", "__declspec", "alignas"}, textAt(index));
        if (textAt(index) == "extern" && code.size() > index + 1 && code[index + 1].isLiteral) {
            index += 2;
            continue;
        }
        if (!isBracketed && !isCalled) {
            break;
        }
        index += isCalled ? 1 : 0;
        int depth = 0;
        do {
            depth += textAt(index) == "[" || textAt(index) == "(" ? 1 : 0;
            depth -= textAt(index) == "]" || textAt(index) == ")" ? 1 : 0;
            ++index;
        } while (depth > 0 && index < code.size());
    }
    return starts;
}

} // namespace

const NamedDecl *commentedDeclaration(const TranslationUnitBindings &unit, const FileOffset &place,
                                      const std::string &text) {
    auto &context = unit.unit->getASTContext();
    SourceLines lines(text);
    auto tokens = sourceTokensOf(text, context.getLangOpts());
    auto comment = wholeCommentAt(lines, tokens, place.offset);
    if (!comment) {
        return nullptr;
    }
    DeclarationFinder finder(context, place, startsBelow(lines, tokens, *comment));
    finder.TraverseDecl(context.getTranslationUnitDecl());
    const auto *found = finder.below ? finder.below : finder.around;
    const auto *described = dyn_cast_or_null<TemplateDecl>(found);
    return described && described->getTemplatedDecl() ? described->getTemplatedDecl() : found;
}

} // namespace riktig
