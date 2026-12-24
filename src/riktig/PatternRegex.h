#pragma once

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Error.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace riktig {

// The regular expressions of `selectionPattern`. `.` also matches line breaks, `^` and `$` match at the start and end
// of each line, and `\A` and `\z` at the start and end of the text. There is at most one capturing group.
//
// `std::regex` can't say these portably, and overflows the stack on a long match; this one runs in time proportional
// to the text times the pattern.
class PatternRegex {
  public:
    // Code point offsets; `end` is exclusive.
    struct Span {
        size_t begin = 0;
        size_t end = 0;
        bool operator==(const Span &) const = default;
    };
    struct Match {
        Span whole;
        std::optional<Span> group;
    };

    static llvm::Expected<PatternRegex> compile(llvm::StringRef pattern);

    [[nodiscard]] size_t groupCount() const { return groupCount_; }
    // The first match at or after `from`, as a backtracking engine would find it.
    [[nodiscard]] std::optional<Match> find(const std::u32string &text, size_t from) const;
    // Whether some match has the group, or without a group the whole match, exactly at `target`.
    [[nodiscard]] bool matchesAt(const std::u32string &text, Span target) const;

    struct CharacterSet {
        std::vector<std::pair<char32_t, char32_t>> ranges;
        // Sets such as `\W` inside a class.
        std::vector<char> escapes;
        bool negated = false;
        [[nodiscard]] bool contains(char32_t character) const;
    };

    enum class Operation {
        Character,
        Any,
        Set,
        LineStart,
        LineEnd,
        TextStart,
        TextEnd,
        WordBoundary,
        NotWordBoundary,
        GroupStart,
        GroupEnd,
        Jump,
        // Tries `next` first, then `other`.
        Split,
        Accept,
    };
    struct Instruction {
        Operation operation = Operation::Accept;
        char32_t character = 0;
        CharacterSet set = {};
        // Relative to this instruction, so that a repeated part can be copied.
        int next = 1;
        int other = 1;
    };

  private:
    struct Run;
    std::vector<Instruction> program_;
    size_t groupCount_ = 0;
};

// The code points of a UTF-8 text; a byte that is not part of a valid sequence is a code point of its own.
// `byteOffsets` gets the offset of each code point, and one more for the end.
std::u32string decodeUtf8(llvm::StringRef text, std::vector<size_t> *byteOffsets = nullptr);

} // namespace riktig
