#include "Locations.h"

#include "PatternRegex.h"
#include "RefusalCodes.h"
#include "Results.h"
#include "SourceText.h"

#include <algorithm>

namespace riktig {

namespace {

constexpr size_t MaximumPlacesListed = 5;
constexpr size_t MaximumCharactersShown = 80;

// The text that patterns are matched against: without a byte order mark, and with `\n` for every line break.
struct PatternSubject {
    std::string text;
    std::vector<size_t> originalOffsets; // of each byte of `text`, and one for the end

    explicit PatternSubject(llvm::StringRef original) {
        size_t start = original.starts_with("\xEF\xBB\xBF") ? 3 : 0;
        for (size_t index = start; index < original.size(); ++index) {
            char character = original[index];
            if (character == '\r' && index + 1 < original.size() && original[index + 1] == '\n') {
                continue;
            }
            originalOffsets.push_back(index);
            // A lone `\r` ends a line too.
            text.push_back(character == '\r' ? '\n' : character);
        }
        originalOffsets.push_back(original.size());
    }
};

bool isTokenCharacter(char32_t character) {
    return character == '_' || character == '$' || character >= 0x80 || (character >= '0' && character <= '9') ||
           (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
}

std::optional<PatternRegex::Span> tokenAt(const std::u32string &text, size_t position) {
    if (position >= text.size() || !isTokenCharacter(text[position])) {
        return std::nullopt;
    }
    PatternRegex::Span token{.begin = position, .end = position};
    while (token.begin > 0 && isTokenCharacter(text[token.begin - 1])) {
        --token.begin;
    }
    while (token.end < text.size() && isTokenCharacter(text[token.end])) {
        ++token.end;
    }
    return token;
}

class Finder {
  public:
    Finder(llvm::StringRef original, llvm::StringRef displayPath)
        : original_(original), displayPath_(displayPath), subject_(original),
          text_(decodeUtf8(subject_.text, &byteOffsets_)) {}

    [[nodiscard]] const std::u32string &text() const { return text_; }

    [[nodiscard]] Position positionOf(size_t character) const {
        return positionOfOffset(original_, subject_.originalOffsets[byteOffsets_[character]]);
    }

    [[nodiscard]] std::optional<size_t> characterAt(Position position) const {
        auto offset = offsetOfPosition(original_, position);
        if (!offset) {
            return std::nullopt;
        }
        auto byte = std::ranges::lower_bound(subject_.originalOffsets, *offset) - subject_.originalOffsets.begin();
        return std::ranges::lower_bound(byteOffsets_, static_cast<size_t>(byte)) - byteOffsets_.begin();
    }

    [[nodiscard]] RefusalReason refusal(const char *code, std::string message, PatternRegex::Span where,
                                        std::string suggestion) const {
        return makeRefusal(
            code, std::move(message),
            FileRange{.file = displayPath_.str(), .start = positionOf(where.begin), .end = positionOf(where.end)},
            std::move(suggestion));
    }

    // The text acted on by each match of a left-to-right scan in which the group takes part.
    [[nodiscard]] std::vector<PatternRegex::Span> matches(const PatternRegex &regex) const {
        std::vector<PatternRegex::Span> found;
        size_t from = 0;
        while (from <= text_.size()) {
            auto match = regex.find(text_, from);
            if (!match) {
                break;
            }
            if (regex.groupCount() == 0) {
                found.push_back(match->whole);
            } else if (match->group) {
                found.push_back(*match->group);
            }
            from = match->whole.end > match->whole.begin ? match->whole.end : match->whole.end + 1;
        }
        return found;
    }

    [[nodiscard]] std::string places(const std::vector<PatternRegex::Span> &spans) const {
        std::string result;
        for (size_t index = 0; index < spans.size() && index < MaximumPlacesListed; ++index) {
            Position position = positionOf(spans[index].begin);
            result += (index == 0 ? "" : ", ") + std::to_string(position.line) + ":" + std::to_string(position.column);
        }
        if (spans.size() > MaximumPlacesListed) {
            result += " and " + std::to_string(spans.size() - MaximumPlacesListed) + " more";
        }
        return result;
    }

    [[nodiscard]] std::string shown(PatternRegex::Span span) const {
        size_t end = std::min(span.end, span.begin + MaximumCharactersShown);
        std::string result =
            subject_.text.substr(byteOffsets_[span.begin], byteOffsets_[end] - byteOffsets_[span.begin]);
        return end < span.end ? result + "…" : result;
    }

  private:
    llvm::StringRef original_;
    llvm::StringRef displayPath_;
    PatternSubject subject_;
    std::vector<size_t> byteOffsets_;
    std::u32string text_;
};

} // namespace

std::optional<RefusalReason> findLocation(const RequestedLocation &requested, LocationKind kind, llvm::StringRef text,
                                          llvm::StringRef displayPath, FoundLocation &found) {
    if (!requested.selectionPattern) {
        found = FoundLocation{.start = *requested.start, .end = requested.end.value_or(*requested.start)};
        return std::nullopt;
    }
    const std::string &pattern = *requested.selectionPattern;
    auto regex = PatternRegex::compile(pattern);
    if (!regex) {
        return makeRefusal(refusal_codes::InvalidSelectionPattern,
                           "selectionPattern `" + pattern +
                               "` is not a supported regular expression: " + llvm::toString(regex.takeError()) + ".",
                           std::nullopt, "Escape characters such as `(`, `.` and `[` that are meant literally.");
    }
    Finder finder(text, displayPath);
    if (!requested.start) {
        if (regex->groupCount() != 1) {
            return makeRefusal(refusal_codes::InvalidSelectionPattern,
                               "Without a line and column, selectionPattern needs exactly one capturing group: the "
                               "thing acted on.",
                               std::nullopt, "Put a group around the target, as in `var (count) = 0;`.");
        }
        auto matches = finder.matches(*regex);
        if (matches.empty()) {
            return makeRefusal(refusal_codes::PatternNotFound,
                               "selectionPattern `" + pattern + "` matches nowhere in " + displayPath.str() + ".",
                               std::nullopt, "Write the pattern from the code as it is in the file now.");
        }
        if (matches.size() > 1) {
            return finder.refusal(refusal_codes::PatternAmbiguous,
                                  "selectionPattern `" + pattern + "` matches more than one place, at " +
                                      finder.places(matches) + ".",
                                  matches.front(), "Include more of the surrounding code, outside the group.");
        }
        auto target = matches.front();
        if (kind == LocationKind::Cursor && tokenAt(finder.text(), target.begin) != target) {
            return finder.refusal(refusal_codes::SelectionPatternMismatch,
                                  "The group of selectionPattern `" + pattern + "` matches `" + finder.shown(target) +
                                      "`, which is not one whole identifier or keyword.",
                                  target, "Put the group around the whole identifier or keyword only.");
        }
        found.start = finder.positionOf(target.begin);
        found.end = kind == LocationKind::Cursor ? found.start : finder.positionOf(target.end);
        return std::nullopt;
    }
    auto begin = finder.characterAt(*requested.start);
    auto end = requested.end ? finder.characterAt(*requested.end) : begin;
    if (!begin || !end || *end < *begin) {
        return makeRefusal(refusal_codes::InvalidLocation, "The range ends before it starts.", std::nullopt,
                           "Leave out the line and column, and let selectionPattern find the place.");
    }
    PatternRegex::Span selected{.begin = *begin, .end = *end};
    if (kind == LocationKind::Cursor) {
        selected = tokenAt(finder.text(), *begin).value_or(PatternRegex::Span{.begin = *begin, .end = *begin});
    }
    if (selected.end > selected.begin && regex->matchesAt(finder.text(), selected)) {
        found = FoundLocation{.start = *requested.start, .end = requested.end.value_or(*requested.start)};
        return std::nullopt;
    }
    auto elsewhere = finder.matches(*regex);
    std::string actual =
        selected.end > selected.begin ? "`" + finder.shown(selected) + "`" : "no identifier or keyword";
    return finder.refusal(
        refusal_codes::SelectionPatternMismatch,
        "selectionPattern `" + pattern + "` does not match the location, which has " + actual + ". " +
            (elsewhere.empty() ? "It matches nowhere in the file." : "It matches at " + finder.places(elsewhere) + "."),
        selected, "Correct the line and column, or leave them out; do not loosen the pattern.");
}

} // namespace riktig
