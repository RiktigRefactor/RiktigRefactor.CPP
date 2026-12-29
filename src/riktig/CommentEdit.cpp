#include "CommentEdit.h"

#include "CommentsOfTools.h"
#include "RefusalCodes.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/JSON.h"

#include <algorithm>
#include <set>
#include <tuple>

namespace riktig {

namespace codes = refusal_codes;

namespace {

constexpr const char *HowToGiveNewText =
    "Give one block comment, or lines that all start with `//`, or all with `///`, in the same column.";

// A text with its tokens, as one language version reads it.
struct ReadText {
    ReadText(llvm::StringRef text, const clang::LangOptions &options)
        : lines(text), tokens(sourceTokensOf(text, options)) {}

    [[nodiscard]] llvm::StringRef text() const { return lines.text(); }
    [[nodiscard]] llvm::StringRef textOf(const SourceToken &token) const {
        return text().slice(token.begin, token.end);
    }

    SourceLines lines;
    std::vector<SourceToken> tokens;
};

// What decides how a text is split into tokens and comments.
auto rulesOfTokens(const clang::LangOptions &options) {
    return std::tuple(options.Trigraphs, options.Digraphs, options.LineComment, options.RawStringLiterals,
                      options.CPlusPlus11, options.CPlusPlus14, options.Char8, options.CPlusPlus20, options.CUDA,
                      options.DollarIdents, options.MicrosoftExt);
}

// The languages that read the text differently, and each with and without trigraphs, which another compiler or
// another `-std` can have.
std::vector<clang::LangOptions> languagesOf(const FileOfComment &file, llvm::StringRef newText) {
    std::vector<clang::LangOptions> candidates;
    bool hasTrigraphs = file.text.contains("?\?") || newText.contains("?\?");
    for (auto options : file.languages) {
        candidates.push_back(options);
        if (hasTrigraphs) {
            options.Trigraphs = !options.Trigraphs;
            candidates.push_back(options);
        }
    }
    std::vector<clang::LangOptions> languages;
    for (const auto &candidate : candidates) {
        if (llvm::none_of(languages, [&](const clang::LangOptions &known) {
                return rulesOfTokens(known) == rulesOfTokens(candidate);
            })) {
            languages.push_back(candidate);
        }
    }
    return languages;
}

// Whether compilers disagree on where a comment ends: for MSVC, a line whose `\` has whitespace after it does not go
// on in the next one.
bool hasCommentThatCompilersEndDifferently(const ReadText &read) {
    bool isUtf8 = llvm::json::isUTF8(read.text());
    return llvm::any_of(read.tokens, [&](const SourceToken &token) {
        if (!token.isComment) {
            return false;
        }
        auto comment = read.textOf(token);
        llvm::SmallVector<llvm::StringRef> lines;
        comment.split(lines, '\n');
        for (size_t index = 0; index + 1 < lines.size(); ++index) {
            auto line = lines[index];
            line.consume_back("\r");
            auto content = line.rtrim(" \t\v\f");
            bool endsInBackslash = content.consume_back("\\") || content.consume_back("?\?/");
            bool hasSpaceAfterBackslash = content.size() + 1 < line.size() && !line.ends_with("?\?/");
            if (!endsInBackslash) {
                continue;
            }
            if (comment.starts_with("//")) {
                // The backslash can be the second half of a character, as in Shift JIS.
                if (hasSpaceAfterBackslash || !isUtf8) {
                    return true;
                }
            } else if (content.ends_with("*") && lines[index + 1].starts_with("/")) {
                return true;
            }
        }
        return false;
    });
}

bool hasLoneCarriageReturn(llvm::StringRef text) {
    for (size_t at = text.find('\r'); at != llvm::StringRef::npos; at = text.find('\r', at + 1)) {
        if (!text.substr(at + 1).starts_with("\n")) {
            return true;
        }
    }
    return false;
}

// Whether a `<` is open before the comment, so that the compiler reads what looks like a comment as a part of the name
// of a header, as in `#include <sys//types.h>`.
bool canBeInHeaderName(llvm::StringRef codeBefore) {
    auto open = codeBefore.rfind('<');
    return open != llvm::StringRef::npos && !codeBefore.substr(open).contains('>');
}

std::optional<std::string> problemInDirective(const ReadText &read, const WholeComment &comment) {
    auto at = llvm::find_if(read.tokens, [&](const SourceToken &token) { return token.begin == comment.begin; });
    size_t index = static_cast<size_t>(at - read.tokens.begin());
    if (!at->isInDirective) {
        auto line = read.text().slice(read.lines.start(comment.firstLine), comment.begin);
        auto code = line.ltrim(" \t");
        code.consume_front("export ");
        if (code.ltrim(" \t").starts_with("import") && canBeInHeaderName(code)) {
            return "the name of a header";
        }
        return std::nullopt;
    }
    size_t hash = index;
    while (!read.tokens[hash].startsDirective) {
        --hash;
    }
    auto name = directiveNameAt(read.text(), read.tokens, hash);
    auto before = read.text().slice(read.tokens[hash].end, comment.begin);
    static const std::set<llvm::StringRef> known{
        "if",    "ifdef",  "ifndef",  "elif",         "elifdef", "elifndef", "else",   "endif",
        "undef", "define", "include", "include_next", "import",  "line",     "pragma",
    };
    if (!known.contains(name) || index < hash + 2) {
        return "the text of a directive that is not one of the usual";
    }
    if (name == "include" || name == "include_next" || name == "import") {
        auto operand = before.ltrim(" \t").drop_front(name.size()).trim(" \t");
        bool isWhole = operand.size() > 1 && ((operand.front() == '"' && operand.back() == '"') ||
                                              (operand.front() == '<' && operand.back() == '>'));
        return isWhole ? std::nullopt : std::optional<std::string>("the name of a header");
    }
    if ((name == "if" || name == "elif") && before.contains("__has_") && canBeInHeaderName(before)) {
        return "the name of a header";
    }
    if (name == "pragma" && index > hash + 2) {
        auto pragma = read.textOf(read.tokens[hash + 2]);
        if (pragma == "region" || pragma == "endregion" || pragma == "mark") {
            return "the text of a `#pragma " + pragma.str() + "`";
        }
    }
    return std::nullopt;
}

// Whether a macro could turn the whitespace before the token into a part of a string, as `#x` does with that inside
// its argument.
bool canBeInStringOfMacro(const FileOfComment &file, const ReadText &read, size_t index) {
    struct Parenthesis {
        llvm::StringRef name;
        size_t index;
    };
    std::vector<Parenthesis> open;
    const SourceToken *previous = nullptr;
    size_t previousIndex = 0;
    for (size_t at = 0; at < index; ++at) {
        const auto &token = read.tokens[at];
        if (token.isComment || token.isInDirective) {
            continue;
        }
        auto text = read.textOf(token);
        if (text == "(") {
            open.push_back({.name = previous ? read.textOf(*previous) : llvm::StringRef(), .index = at});
        } else if (text == ")" && !open.empty()) {
            open.pop_back();
        }
        previous = &token;
        previousIndex = at;
    }
    return llvm::any_of(open, [&](const Parenthesis &parenthesis) {
        // The whitespace at both ends of an argument is left out.
        bool isAtEnd = previousIndex == parenthesis.index ||
                       (parenthesis.index == open.back().index && read.textOf(read.tokens[index]) == ")");
        return !isAtEnd && file.canBeMacro(parenthesis.name);
    });
}

// Whether both have the same tokens and directives, and the same comments but for the edited one.
bool haveSameCode(const FileOfComment &file, const ReadText &before, const ReadText &after, TextSpan old,
                  TextSpan written) {
    auto isEdited = [](const SourceToken &token, TextSpan span) {
        return token.isComment && span.begin <= token.begin && token.begin < span.end;
    };
    auto skipEdited = [&](const std::vector<SourceToken> &tokens, size_t index, TextSpan span) {
        while (index < tokens.size() && isEdited(tokens[index], span)) {
            ++index;
        }
        return index;
    };
    size_t left = 0;
    size_t right = 0;
    while (true) {
        left = skipEdited(before.tokens, left, old);
        right = skipEdited(after.tokens, right, written);
        if (left == before.tokens.size() || right == after.tokens.size()) {
            return left == before.tokens.size() && right == after.tokens.size();
        }
        const auto &one = before.tokens[left];
        const auto &other = after.tokens[right];
        if (before.textOf(one) != after.textOf(other) || one.isComment != other.isComment ||
            one.startsDirective != other.startsDirective || one.isInDirective != other.isInDirective) {
            return false;
        }
        if (!one.isComment && one.hasSpaceBefore != other.hasSpaceBefore) {
            bool isLineStart = one.startsDirective;
            if (!isLineStart && (one.isInDirective || canBeInStringOfMacro(file, before, left))) {
                return false;
            }
        }
        ++left;
        ++right;
    }
}

class CommentEditor {
  public:
    CommentEditor(const FileOfComment &file, llvm::StringRef newText) : file_(file) {
        for (const auto &language : languagesOf(file, newText)) {
            languages_.push_back(language);
            before_.emplace_back(file.text, language);
        }
    }

    CommentPlan plan(TextSpan selection, const std::optional<std::string> &newText) {
        auto text = file_.text;
        auto selected = text.slice(selection.begin, selection.end);
        unsigned begin = selection.end - static_cast<unsigned>(selected.ltrim().size());
        unsigned end = begin + static_cast<unsigned>(selected.trim().size());
        const auto &lines = before_.front().lines;
        auto old = wholeCommentAt(lines, before_.front().tokens, begin);
        if (!old) {
            return refuse(codes::NotOneWholeComment, "The range does not start with a comment.",
                          "Select exactly one whole comment.");
        }
        old_ = old;
        if (old->begin != begin || old->end != end) {
            return refuse(codes::NotOneWholeComment,
                          "The range is not exactly one whole comment. The whole comment at its start is:\n" +
                              old->textIn(text),
                          "Select all of it and nothing else. To keep some of its lines, use change-comment with them "
                          "in the new text.");
        }
        if (auto problem = problemInDirective(before_.front(), *old)) {
            return refuse(codes::NotOneWholeComment, "The range can be in " + *problem + ", which is no comment.");
        }
        if (auto generator = codeGeneratorThatReads(old->textIn(text), text)) {
            return refuseAsRead("The old comment", *generator);
        }
        if (auto refusal = checkFile()) {
            return {.edit = std::nullopt, .refusal = std::move(refusal)};
        }
        return newText ? planChange(*newText) : planRemoval();
    }

  private:
    CommentPlan refuse(const char *code, std::string message, std::string suggestion = {}) const {
        return {
            .edit = std::nullopt,
            .refusal =
                CommentRefusal{
                    .code = code,
                    .message = std::move(message),
                    .suggestion = std::move(suggestion),
                    .comment = old_,
                },
        };
    }

    [[nodiscard]] CommentPlan refuseAsRead(const std::string &which, const std::string &generator) const {
        return refuse(codes::CommentReadByLanguage, which + " is one that a program makes code of: " + generator + ".",
                      "Change it by hand, as a change of the program.");
    }

    [[nodiscard]] std::optional<CommentRefusal> checkFile() const {
        if (hasLoneCarriageReturn(file_.text)) {
            return refuse(codes::UnsupportedLayout,
                          "The file has a carriage return that is not a part of a line break, "
                          "and compilers disagree on whether it ends a line.")
                .refusal;
        }
        for (const auto &read : before_) {
            if (wholeCommentAt(read.lines, read.tokens, old_->begin) != old_) {
                return refuse(codes::UnsupportedLayout,
                              "Where the comment ends depends on the language version, because of a trigraph or a raw "
                              "string.")
                    .refusal;
            }
            if (hasCommentThatCompilersEndDifferently(read)) {
                return refuse(
                           codes::UnsupportedLayout,
                           "The file has a line comment that ends in a backslash with whitespace after it, or in one "
                           "that can be a part of another character, and compilers disagree on whether it goes on "
                           "in the next line.",
                           "Delete the backslash or the whitespace first.")
                    .refusal;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] CommentPlan planRemoval() const {
        auto deletion = spanToDelete(*old_, before_.front().lines);
        auto edit = editWith(deletion.span, "", {});
        if (!edit && deletion.hasTextAfter) {
            edit = editWith(deletion.span, " ", {});
        }
        if (!edit) {
            return refuseAsOtherCode();
        }
        return {.edit = std::move(edit), .refusal = std::nullopt};
    }

    [[nodiscard]] CommentPlan refuseAsOtherCode() const {
        return refuse(codes::CodeWouldChange, "The compiler would read other code after the edit.");
    }

    [[nodiscard]] CommentPlan planChange(llvm::StringRef newText) const {
        if (newText.trim().empty()) {
            return refuse(codes::NewTextNotOneComment, "The new text is empty.",
                          "To delete the comment, use remove-comment.");
        }
        if (auto problem = problemWithCharactersOf(newText)) {
            return refuse(codes::NewTextNotOneComment, *problem);
        }
        auto newComment = laidOutInPlaceOf(*old_, newText, before_.front().lines);
        if (newComment == old_->textIn(file_.text)) {
            return refuse(codes::CommentUnchanged, "The comment already has that text.");
        }
        auto span = spanToReplace(*old_, before_.front().lines);
        auto after = textAfter(span, newComment);
        TextSpan written{.begin = span.begin, .end = span.begin + static_cast<unsigned>(newComment.size())};
        for (const auto &language : languages_) {
            ReadText read(after, language);
            auto comment = wholeCommentAt(read.lines, read.tokens, written.begin);
            if (!comment || comment->begin != written.begin || comment->end != written.end ||
                hasCommentThatCompilersEndDifferently(read)) {
                return refuse(codes::NewTextNotOneComment,
                              "The new text would not be one whole comment in the file: it has a line that is no "
                              "comment, ends before its end or goes on in the code after it, forms one comment with "
                              "those beside it, or has a line that a tool reads, which is a comment of its own.",
                              HowToGiveNewText);
            }
        }
        if (auto generator = codeGeneratorThatReads(newComment, file_.text)) {
            return refuseAsRead("The new comment", *generator);
        }
        auto edit = editWith(span, newComment, written);
        if (!edit) {
            return refuseAsOtherCode();
        }
        edit->writesComment = true;
        return {.edit = std::move(edit), .refusal = std::nullopt};
    }

    static std::optional<std::string> problemWithCharactersOf(llvm::StringRef newText) {
        if (!llvm::json::isUTF8(newText)) {
            return "The new text is not valid UTF-8.";
        }
        if (llvm::any_of(newText.trim(), [](char character) {
                auto code = static_cast<unsigned char>(character);
                return (code < 0x20 && character != '\t' && character != '\n' && character != '\r') || code == 0x7F;
            })) {
            return "The new text has a control character, which compilers can read in different ways.";
        }
        auto content = newText.trim();
        if (content.starts_with("//") && (content.ends_with("\\") || content.ends_with("?\?/"))) {
            return "The new text ends in a backslash, so the comment would go on in the next line.";
        }
        return std::nullopt;
    }

    [[nodiscard]] std::string textAfter(TextSpan span, llvm::StringRef replacement) const {
        return (file_.text.take_front(span.begin) + replacement + file_.text.drop_front(span.end)).str();
    }

    // The edit, when it leaves the code as it is.
    [[nodiscard]] std::optional<CommentEdit> editWith(TextSpan span, llvm::StringRef replacement,
                                                      TextSpan written) const {
        auto after = textAfter(span, replacement);
        for (size_t index = 0; index < languages_.size(); ++index) {
            ReadText read(after, languages_[index]);
            if (!haveSameCode(file_, before_[index], read, {.begin = old_->begin, .end = old_->end}, written)) {
                return std::nullopt;
            }
        }
        return CommentEdit{
            .old = *old_,
            .span = span,
            .newText = replacement.str(),
            .fileText = std::move(after),
        };
    }

    const FileOfComment &file_;
    std::vector<clang::LangOptions> languages_;
    std::vector<ReadText> before_;
    std::optional<WholeComment> old_;
};

} // namespace

CommentPlan planCommentEdit(const FileOfComment &file, TextSpan selection, const std::optional<std::string> &newText) {
    return CommentEditor(file, newText.value_or("")).plan(selection, newText);
}

} // namespace riktig
