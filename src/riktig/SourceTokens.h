#pragma once

#include "clang/Basic/LangOptions.h"
#include "llvm/ADT/StringRef.h"

#include <optional>
#include <string>
#include <vector>

// The tokens and lines of a source file as it is written, before preprocessing, so that they are the same in every
// configuration.
namespace riktig {

struct SourceToken {
    unsigned begin = 0;
    unsigned end = 0;
    bool isComment = false;
    bool isLiteral = false;
    // A `#` that starts a directive.
    bool startsDirective = false;
    bool isInDirective = false;
    // Whether whitespace, a line break or a comment is before it.
    bool hasSpaceBefore = false;
};

std::vector<SourceToken> sourceTokensOf(llvm::StringRef text, const clang::LangOptions &options);

// Lines are counted from 0, and end with `\n` or `\r\n`.
class SourceLines {
  public:
    explicit SourceLines(llvm::StringRef text);

    [[nodiscard]] llvm::StringRef text() const { return text_; }
    [[nodiscard]] size_t last() const { return starts_.size() - 1; }
    [[nodiscard]] size_t at(unsigned offset) const;
    // After a byte order mark.
    [[nodiscard]] unsigned start(size_t line) const;
    // Before the line break.
    [[nodiscard]] unsigned end(size_t line) const;
    // After the line break.
    [[nodiscard]] unsigned next(size_t line) const;
    [[nodiscard]] bool isBlank(size_t line) const { return isBlank(start(line), end(line)); }
    [[nodiscard]] bool isBlank(unsigned begin, unsigned end) const;
    // The line break of the line, or that of the file when the line has none.
    [[nodiscard]] std::string breakOf(size_t line) const;

  private:
    llvm::StringRef text_;
    std::vector<unsigned> starts_;
};

// The name of the directive that the `#` at `index` starts, such as `define`, or nothing.
llvm::StringRef directiveNameAt(llvm::StringRef text, const std::vector<SourceToken> &tokens, size_t index);

} // namespace riktig
