#include "WholeComments.h"

#include "CommentsOfTools.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringExtras.h"

#include <algorithm>

namespace riktig {

namespace {

constexpr const char *Whitespace = " \t\v\f\r\n";

bool isWhitespace(char character) { return llvm::StringRef(Whitespace).contains(character); }

// What the lines of one run have in common, or nothing for a comment that is alone.
std::string kindOf(llvm::StringRef comment) {
    if (comment.starts_with("/*") || toolThatReads(comment)) {
        return "";
    }
    if (comment.starts_with("//!")) {
        return "//!";
    }
    return comment.starts_with("///") && !comment.starts_with("////") ? "///" : "//";
}

// How many characters are before the offset on its line.
size_t columnOf(const SourceLines &lines, unsigned offset) {
    auto before = lines.text().slice(lines.start(lines.at(offset)), offset);
    return llvm::count_if(before,
                          [](char character) { return (static_cast<unsigned char>(character) & 0xC0) != 0x80; });
}

// As wide as what is before the comment on its line, with a space for each character that is no whitespace.
std::string indentationTo(const WholeComment &comment, const SourceLines &lines) {
    std::string indentation;
    for (char character : lines.text().slice(lines.start(comment.firstLine), comment.begin)) {
        bool goesOnInCharacter = (static_cast<unsigned char>(character) & 0xC0) == 0x80;
        if (!goesOnInCharacter) {
            indentation += isWhitespace(character) ? character : ' ';
        }
    }
    return indentation;
}

llvm::StringRef commonStart(llvm::StringRef one, llvm::StringRef other) {
    size_t length = 0;
    while (length < std::min(one.size(), other.size()) && one[length] == other[length]) {
        ++length;
    }
    return one.take_front(length);
}

std::vector<llvm::StringRef> withoutCommonIndentation(llvm::ArrayRef<llvm::StringRef> lines) {
    std::optional<llvm::StringRef> common;
    for (auto line : lines) {
        auto content = line.ltrim(" \t");
        if (!content.empty()) {
            auto indentation = line.drop_back(content.size());
            common = common ? commonStart(*common, indentation) : indentation;
        }
    }
    std::vector<llvm::StringRef> result;
    for (auto line : lines) {
        result.push_back(line.trim(" \t").empty() ? llvm::StringRef() : line.drop_front(common->size()));
    }
    return result;
}

// The lines of the comment, and the smaller of the groups of blank lines before and after it, or both at the start or
// the end of the file.
TextSpan linesToDelete(const WholeComment &comment, const SourceLines &lines) {
    size_t first = comment.firstLine;
    size_t last = comment.lastLine;
    while (first > 0 && lines.isBlank(first - 1)) {
        --first;
    }
    while (last < lines.last() && lines.isBlank(last + 1)) {
        ++last;
    }
    if (first > 0 && last < lines.last()) {
        if (last - comment.lastLine >= comment.firstLine - first) {
            last = comment.lastLine;
        } else {
            first = comment.firstLine;
        }
    }
    return {.begin = lines.start(first), .end = lines.next(last)};
}

} // namespace

std::vector<WholeComment> wholeCommentsOf(const SourceLines &lines, llvm::ArrayRef<SourceToken> tokens) {
    std::vector<WholeComment> found;
    std::string lastKind;
    size_t lastColumn = 0;
    for (const auto &token : tokens) {
        if (!token.isComment) {
            continue;
        }
        auto text = lines.text().slice(token.begin, token.end).rtrim(Whitespace);
        unsigned end = token.begin + static_cast<unsigned>(text.size());
        size_t line = lines.at(token.begin);
        size_t column = columnOf(lines, token.begin);
        auto kind = kindOf(text);
        bool goesOn = !kind.empty() && kind == lastKind && column == lastColumn && found.back().lastLine + 1 == line &&
                      lines.isBlank(lines.start(line), token.begin);
        if (goesOn) {
            found.back().end = end;
            found.back().lastLine = lines.at(end);
        } else {
            found.push_back({
                .begin = token.begin,
                .end = end,
                .firstLine = line,
                .lastLine = lines.at(end),
                .isBlock = text.starts_with("/*"),
            });
        }
        lastKind = kind;
        lastColumn = column;
    }
    return found;
}

std::optional<WholeComment> wholeCommentAt(const SourceLines &lines, const std::vector<SourceToken> &tokens,
                                           unsigned offset) {
    auto at = llvm::find_if(tokens, [&](const SourceToken &token) {
        return token.isComment && token.begin <= offset && offset < token.end;
    });
    if (at == tokens.end()) {
        return std::nullopt;
    }
    // A run has all of its comments on consecutive lines, so nothing beyond them needs a look.
    auto areOnConsecutiveLines = [&](const SourceToken &one, const SourceToken &other) {
        return one.isComment && other.isComment && lines.at(one.end) + 1 == lines.at(other.begin);
    };
    auto first = at;
    while (first != tokens.begin() && areOnConsecutiveLines(*std::prev(first), *first)) {
        --first;
    }
    auto end = std::next(at);
    while (end != tokens.end() && areOnConsecutiveLines(*std::prev(end), *end)) {
        ++end;
    }
    for (const auto &comment : wholeCommentsOf(lines, llvm::ArrayRef(&*first, static_cast<size_t>(end - first)))) {
        if (comment.begin <= offset && offset < comment.end) {
            return comment;
        }
    }
    return std::nullopt;
}

std::string laidOutInPlaceOf(const WholeComment &old, llvm::StringRef newText, const SourceLines &lines) {
    llvm::SmallVector<llvm::StringRef> given;
    // Line breaks are `\n`, `\r\n` or `\r`.
    std::string normalized;
    auto content = newText.trim(Whitespace);
    for (size_t index = 0; index < content.size(); ++index) {
        if (content[index] == '\r') {
            normalized += '\n';
            index += content.substr(index + 1).starts_with("\n") ? 1 : 0;
        } else {
            normalized += content[index];
        }
    }
    llvm::StringRef(normalized).split(given, '\n');
    auto further = withoutCommonIndentation(llvm::ArrayRef(given).drop_front());
    auto isEmpty = [](llvm::StringRef line) { return line.empty(); };
    bool hasStars = given.front().starts_with("/*") && !llvm::all_of(further, isEmpty) &&
                    llvm::all_of(further, [](llvm::StringRef line) { return line.empty() || line.starts_with("*"); });
    auto indentation = indentationTo(old, lines) + (hasStars ? " " : "");
    auto lineBreak = lines.breakOf(old.firstLine);
    std::string result = given.front().str();
    for (auto line : further) {
        result += lineBreak;
        if (!line.empty()) {
            result += indentation;
            result += line;
        }
    }
    return result;
}

TextSpan spanToReplace(const WholeComment &old, const SourceLines &lines) {
    return {.begin = old.begin, .end = old.isBlock ? old.end : lines.end(old.lastLine)};
}

Deletion spanToDelete(const WholeComment &comment, const SourceLines &lines) {
    auto text = lines.text();
    unsigned lineStart = lines.start(comment.firstLine);
    unsigned lineEnd = lines.end(comment.lastLine);
    bool isFirstOnLine = lines.isBlank(lineStart, comment.begin);
    auto after = text.slice(comment.end, lineEnd);
    if (isFirstOnLine && after.trim(" \t").empty()) {
        return {.span = linesToDelete(comment, lines), .hasTextAfter = false};
    }
    if (isFirstOnLine && after.ltrim(" \t") == "\\") {
        // Alone on its lines in a directive that goes on.
        return {.span = {.begin = lineStart, .end = lines.next(comment.lastLine)}, .hasTextAfter = false};
    }
    unsigned before = comment.begin;
    while (before > lineStart && isWhitespace(text[before - 1])) {
        --before;
    }
    if (after.trim(Whitespace).empty()) {
        return {.span = {.begin = before, .end = lineEnd}, .hasTextAfter = false};
    }
    unsigned next = lineEnd - static_cast<unsigned>(after.ltrim(Whitespace).size());
    if (isFirstOnLine) {
        return {.span = {.begin = comment.begin, .end = next}, .hasTextAfter = true};
    }
    bool needsNoSpace =
        llvm::StringRef("([").contains(text[before - 1]) || llvm::StringRef(")];,").contains(text[next]);
    if (needsNoSpace) {
        return {.span = {.begin = before, .end = next}, .hasTextAfter = true};
    }
    // Whitespace on one side only stays.
    return {
        .span = {.begin = next > comment.end ? before : comment.begin, .end = comment.end},
        .hasTextAfter = true,
    };
}

} // namespace riktig
