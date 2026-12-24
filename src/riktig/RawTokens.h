#pragma once

#include "llvm/ADT/StringRef.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace riktig {

struct RawIdentifier {
    unsigned offset = 0;
    llvm::StringRef text;
    // The directive's name ("define", "include", ...) when the identifier is on a preprocessor directive line.
    llvm::StringRef directive;
};

// Lexes C++ source without preprocessing, so identifiers in comments and string literals are not reported.
void forEachRawIdentifier(llvm::StringRef source, const std::function<void(const RawIdentifier &)> &visit);

struct CommentRange {
    unsigned begin = 0;
    unsigned end = 0;
};

// The comments of C++ source, in order, without the line break that ends a `//` comment.
std::vector<CommentRange> commentsIn(llvm::StringRef source);

// The source with each comment replaced by as many spaces, so offsets stay the same.
std::string withCommentsBlanked(llvm::StringRef source);

// Where the comments directly above the line that starts at `lineStart` begin, which is the start of a line; or
// `lineStart` when the line above is not the end of a comment that starts its own line.
unsigned startOfCommentsAbove(llvm::StringRef source, unsigned lineStart);

std::optional<std::string> identifierAt(llvm::StringRef source, unsigned offset);

// Start of the identifier containing the cursor, or ending right before it.
std::optional<unsigned> identifierStartAround(llvm::StringRef source, unsigned cursorOffset);

bool isCppKeyword(llvm::StringRef name);

// A string or character literal that spans lines, such as a raw string literal, whose text re-indenting would change.
bool hasLiteralSpanningLines(llvm::StringRef source);

bool hasPreprocessorDirective(llvm::StringRef source);

} // namespace riktig
