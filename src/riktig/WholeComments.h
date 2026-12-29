#pragma once

#include "SourceTokens.h"

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"

#include <optional>
#include <string>
#include <vector>

namespace riktig {

// A block comment, or a run of line comments on consecutive lines that start in the same column, as the
// specification's refactorings/change-comment.md defines it. Its end is after its last character that is no whitespace.
struct WholeComment {
    unsigned begin = 0;
    unsigned end = 0;
    size_t firstLine = 0;
    size_t lastLine = 0;
    bool isBlock = false;

    [[nodiscard]] std::string textIn(llvm::StringRef source) const { return source.slice(begin, end).str(); }
    bool operator==(const WholeComment &) const = default;
};

std::vector<WholeComment> wholeCommentsOf(const SourceLines &lines, llvm::ArrayRef<SourceToken> tokens);

// The one that holds the offset.
std::optional<WholeComment> wholeCommentAt(const SourceLines &lines, const std::vector<SourceToken> &tokens,
                                           unsigned offset);

struct TextSpan {
    unsigned begin = 0;
    unsigned end = 0;
};

// The new text with its further lines in the column of the old comment, and with the line breaks of the file.
std::string laidOutInPlaceOf(const WholeComment &old, llvm::StringRef newText, const SourceLines &lines);

// What a new comment replaces: a line comment goes on to the end of its line.
TextSpan spanToReplace(const WholeComment &old, const SourceLines &lines);

struct Deletion {
    TextSpan span;
    // Whether other text than whitespace is after the comment on its line, so that a space can take its place.
    bool hasTextAfter = false;
};

// The comment, with the lines or the whitespace that it leaves behind.
Deletion spanToDelete(const WholeComment &comment, const SourceLines &lines);

} // namespace riktig
