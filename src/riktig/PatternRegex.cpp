#include "PatternRegex.h"

#include "llvm/ADT/STLExtras.h"

#include <algorithm>

namespace riktig {

namespace {

using Instruction = PatternRegex::Instruction;
using Operation = PatternRegex::Operation;
using CharacterSet = PatternRegex::CharacterSet;
using Program = std::vector<Instruction>;

constexpr size_t MaximumProgramLength = 20000;
constexpr unsigned MaximumRepetition = 1000;
constexpr int MaximumNesting = 100;

bool isAsciiDigit(char32_t character) { return character >= '0' && character <= '9'; }

bool isAsciiLetter(char32_t character) {
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
}

// Characters outside ASCII count, as identifiers may hold them.
bool isWordCharacter(char32_t character) {
    return isAsciiLetter(character) || isAsciiDigit(character) || character == '_' || character >= 0x80;
}

bool isSpace(char32_t character) { return character == ' ' || (character >= '\t' && character <= '\r'); }

bool matchesEscape(char escape, char32_t character) {
    switch (escape) {
    case 'd':
        return isAsciiDigit(character);
    case 'D':
        return !isAsciiDigit(character);
    case 'w':
        return isWordCharacter(character);
    case 'W':
        return !isWordCharacter(character);
    case 's':
        return isSpace(character);
    default:
        return !isSpace(character);
    }
}

class Parser {
  public:
    explicit Parser(llvm::StringRef pattern) : pattern_(decodeUtf8(pattern)) {}

    llvm::Expected<Program> parse() {
        Program program = alternatives();
        if (error_.empty() && position_ < pattern_.size()) {
            error_ = "a `)` has no `(`";
        }
        if (!error_.empty()) {
            return llvm::createStringError(std::errc::invalid_argument, "%s", error_.c_str());
        }
        program.push_back(Instruction{.operation = Operation::Accept});
        return program;
    }

    [[nodiscard]] size_t groupCount() const { return groupCount_; }

  private:
    [[nodiscard]] bool atEnd() const { return position_ >= pattern_.size() || !error_.empty(); }
    bool consume(char32_t character) {
        if (atEnd() || pattern_[position_] != character) {
            return false;
        }
        ++position_;
        return true;
    }
    void fail(const char *message) {
        if (error_.empty()) {
            error_ = message;
        }
    }
    void append(Program &program, const Program &part) {
        if (program.size() + part.size() > MaximumProgramLength) {
            fail("the pattern is too long");
            return;
        }
        program.insert(program.end(), part.begin(), part.end());
    }

    Program alternatives() {
        Program program = sequence();
        if (!consume('|')) {
            return program;
        }
        if (++nesting_ > MaximumNesting) {
            fail("the pattern is nested too deeply");
            return {};
        }
        Program rest = alternatives();
        --nesting_;
        Program result{Instruction{.operation = Operation::Split, .other = static_cast<int>(program.size()) + 2}};
        append(result, program);
        result.push_back(Instruction{.operation = Operation::Jump, .next = static_cast<int>(rest.size()) + 1});
        append(result, rest);
        return result;
    }

    Program sequence() {
        Program program;
        while (!atEnd() && pattern_[position_] != '|' && pattern_[position_] != ')') {
            bool repeatable = true;
            Program part = atom(repeatable);
            append(program, repeat(std::move(part), repeatable));
        }
        return program;
    }

    static Program one(Operation operation, char32_t character = 0) {
        return {Instruction{.operation = operation, .character = character}};
    }

    Program atom(bool &repeatable) {
        char32_t character = pattern_[position_++];
        switch (character) {
        case '.':
            return one(Operation::Any);
        case '^':
            repeatable = false;
            return one(Operation::LineStart);
        case '$':
            repeatable = false;
            return one(Operation::LineEnd);
        case '(':
            return group();
        case '[':
            return characterClass();
        case '\\':
            return escape(repeatable);
        case '*':
        case '+':
        case '?':
            fail("a quantifier has nothing to repeat");
            return {};
        default:
            return one(Operation::Character, character);
        }
    }

    Program group() {
        bool captures = true;
        if (consume('?')) {
            if (!consume(':')) {
                fail("of the `(?` groups only `(?:` is supported");
                return {};
            }
            captures = false;
        }
        if (captures && ++groupCount_ > 1) {
            fail("there is more than one capturing group; write the others as `(?:…)`");
            return {};
        }
        if (++nesting_ > MaximumNesting) {
            fail("the pattern is nested too deeply");
            return {};
        }
        Program body = alternatives();
        --nesting_;
        if (!consume(')')) {
            fail("a `(` has no `)`");
            return {};
        }
        if (!captures) {
            return body;
        }
        Program program = one(Operation::GroupStart);
        append(program, body);
        program.push_back(Instruction{.operation = Operation::GroupEnd});
        return program;
    }

    // The character that an escape in or outside a class stands for, after the `\`.
    std::optional<char32_t> escapedCharacter(char32_t character) {
        switch (character) {
        case 'n':
            return '\n';
        case 'r':
            return '\r';
        case 't':
            return '\t';
        case 'f':
            return '\f';
        case 'v':
            return '\v';
        default:
            if (isAsciiLetter(character) || isAsciiDigit(character)) {
                return std::nullopt;
            }
            return character;
        }
    }

    Program escape(bool &repeatable) {
        if (position_ >= pattern_.size()) {
            fail("the pattern ends with a `\\`");
            return {};
        }
        char32_t character = pattern_[position_++];
        switch (character) {
        case 'A':
            repeatable = false;
            return one(Operation::TextStart);
        case 'z':
            repeatable = false;
            return one(Operation::TextEnd);
        case 'b':
            repeatable = false;
            return one(Operation::WordBoundary);
        case 'B':
            repeatable = false;
            return one(Operation::NotWordBoundary);
        case 'd':
        case 'D':
        case 'w':
        case 'W':
        case 's':
        case 'S': {
            Program program = one(Operation::Set);
            program.front().set.escapes.push_back(static_cast<char>(character));
            return program;
        }
        default:
            if (auto escaped = escapedCharacter(character)) {
                return one(Operation::Character, *escaped);
            }
            fail("an escape is not supported");
            return {};
        }
    }

    // One character of a class, or nothing when it was a set such as `\d`, which is added to `set`.
    std::optional<char32_t> classCharacter(CharacterSet &set) {
        char32_t character = pattern_[position_++];
        if (character != '\\' || position_ >= pattern_.size()) {
            return character;
        }
        char32_t escaped = pattern_[position_++];
        if (llvm::StringRef("dDwWsS").contains(static_cast<char>(escaped)) && escaped < 0x80) {
            set.escapes.push_back(static_cast<char>(escaped));
            return std::nullopt;
        }
        if (escaped == 'b') {
            return '\b';
        }
        auto result = escapedCharacter(escaped);
        if (!result) {
            fail("an escape is not supported");
        }
        return result;
    }

    Program characterClass() {
        Program program = one(Operation::Set);
        CharacterSet &set = program.front().set;
        set.negated = consume('^');
        while (!atEnd() && pattern_[position_] != ']') {
            auto first = classCharacter(set);
            if (!first) {
                continue;
            }
            auto last = first;
            if (position_ + 1 < pattern_.size() && pattern_[position_] == '-' && pattern_[position_ + 1] != ']') {
                ++position_;
                last = classCharacter(set);
                if (!last || *last < *first) {
                    fail("a range in a class is out of order");
                    return {};
                }
            }
            set.ranges.emplace_back(*first, *last);
        }
        if (!consume(']')) {
            fail("a `[` has no `]`");
        }
        return program;
    }

    std::optional<unsigned> number() {
        unsigned value = 0;
        size_t start = position_;
        while (!atEnd() && isAsciiDigit(pattern_[position_])) {
            value = std::min((value * 10) + (pattern_[position_++] - '0'), MaximumRepetition + 1);
        }
        return position_ == start ? std::nullopt : std::optional(value);
    }

    // `{n}`, `{n,}` or `{n,m}`; a `{` that starts none of these is itself.
    bool bounds(unsigned &least, std::optional<unsigned> &most) {
        size_t start = position_;
        if (consume('{')) {
            if (auto first = number()) {
                least = *first;
                most = first;
                if (consume(',')) {
                    most = number();
                }
                if (consume('}')) {
                    return true;
                }
            }
        }
        position_ = start;
        return false;
    }

    Program repeat(Program part, bool repeatable) {
        unsigned least = 0;
        std::optional<unsigned> most;
        if (consume('*')) {
        } else if (consume('+')) {
            least = 1;
        } else if (consume('?')) {
            most = 1;
        } else if (!bounds(least, most)) {
            return part;
        }
        bool lazy = consume('?');
        if (!repeatable) {
            fail("a quantifier has nothing to repeat");
            return part;
        }
        if (least > MaximumRepetition || (most && (*most > MaximumRepetition || *most < least))) {
            fail("a repetition is out of order or too large");
            return part;
        }
        // Tries to enter the repeated part before skipping it, unless lazy.
        auto split = [lazy](int enter, int skip) {
            return Instruction{
                .operation = Operation::Split,
                .next = lazy ? skip : enter,
                .other = lazy ? enter : skip,
            };
        };
        int length = static_cast<int>(part.size());
        Program program;
        for (unsigned count = 0; count < least && error_.empty(); ++count) {
            append(program, part);
        }
        if (!most) {
            program.push_back(split(1, length + 2));
            append(program, part);
            program.push_back(Instruction{.operation = Operation::Jump, .next = -(length + 1)});
            return program;
        }
        for (unsigned count = least; count < *most && error_.empty(); ++count) {
            program.push_back(split(1, length + 1));
            append(program, part);
        }
        return program;
    }

    std::u32string pattern_;
    size_t position_ = 0;
    size_t groupCount_ = 0;
    int nesting_ = 0;
    std::string error_;
};

} // namespace

bool PatternRegex::CharacterSet::contains(char32_t character) const {
    bool inside =
        llvm::any_of(ranges,
                     [&](const auto &range) { return character >= range.first && character <= range.second; }) ||
        llvm::any_of(escapes, [&](char escape) { return matchesEscape(escape, character); });
    return inside != negated;
}

llvm::Expected<PatternRegex> PatternRegex::compile(llvm::StringRef pattern) {
    Parser parser(pattern);
    auto program = parser.parse();
    if (!program) {
        return program.takeError();
    }
    PatternRegex regex;
    regex.program_ = std::move(*program);
    regex.groupCount_ = parser.groupCount();
    return regex;
}

// Runs every way through the program side by side, in order of priority.
struct PatternRegex::Run {
    static constexpr size_t Unset = static_cast<size_t>(-1);
    struct Thread {
        size_t instruction;
        size_t matchStart;
        size_t groupStart = Unset;
        size_t groupEnd = Unset;
    };

    const Program &program;
    const std::u32string &text;
    // With a target, two threads at one instruction differ in whether their group can still match it.
    std::optional<Span> target;
    std::vector<size_t> visitedAt = std::vector<size_t>(program.size() * 9, Unset);

    [[nodiscard]] size_t stateOf(const Thread &thread) const {
        if (!target) {
            return thread.instruction * 9;
        }
        auto compare = [](size_t actual, size_t wanted) { return actual == Unset ? 0 : actual == wanted ? 1 : 2; };
        return (thread.instruction * 9) + (compare(thread.groupStart, target->begin) * 3) +
               compare(thread.groupEnd, target->end);
    }

    [[nodiscard]] bool isBoundary(size_t position) const {
        bool before = position > 0 && isWordCharacter(text[position - 1]);
        bool after = position < text.size() && isWordCharacter(text[position]);
        return before != after;
    }

    // Follows the instructions that consume nothing, and collects the threads that wait for a character.
    void add(std::vector<Thread> &threads, const Thread &first, size_t position) {
        llvm::SmallVector<Thread, 16> pending{first};
        while (!pending.empty()) {
            Thread thread = pending.pop_back_val();
            size_t state = stateOf(thread);
            if (visitedAt[state] == position) {
                continue;
            }
            visitedAt[state] = position;
            const Instruction &instruction = program[thread.instruction];
            auto follow = [&](int offset) {
                Thread followed = thread;
                followed.instruction += offset;
                pending.push_back(followed);
            };
            auto followIf = [&](bool holds) {
                if (holds) {
                    follow(instruction.next);
                }
            };
            switch (instruction.operation) {
            case Operation::Jump:
                follow(instruction.next);
                break;
            case Operation::Split:
                // The last pushed is followed first.
                follow(instruction.other);
                follow(instruction.next);
                break;
            case Operation::LineStart:
                followIf(position == 0 || text[position - 1] == '\n');
                break;
            case Operation::LineEnd:
                followIf(position == text.size() || text[position] == '\n');
                break;
            case Operation::TextStart:
                followIf(position == 0);
                break;
            case Operation::TextEnd:
                followIf(position == text.size());
                break;
            case Operation::WordBoundary:
                followIf(isBoundary(position));
                break;
            case Operation::NotWordBoundary:
                followIf(!isBoundary(position));
                break;
            case Operation::GroupStart:
                thread.groupStart = position;
                thread.groupEnd = Unset;
                follow(instruction.next);
                break;
            case Operation::GroupEnd:
                thread.groupEnd = position;
                follow(instruction.next);
                break;
            default:
                threads.push_back(thread);
                break;
            }
        }
    }

    [[nodiscard]] static bool consumes(const Instruction &instruction, char32_t character) {
        switch (instruction.operation) {
        case Operation::Any:
            return true;
        case Operation::Character:
            return instruction.character == character;
        case Operation::Set:
            return instruction.set.contains(character);
        default:
            return false;
        }
    }
};

std::optional<PatternRegex::Match> PatternRegex::find(const std::u32string &text, size_t from) const {
    Run run{.program = program_, .text = text, .target = std::nullopt};
    std::vector<Run::Thread> current;
    std::vector<Run::Thread> next;
    std::optional<Match> match;
    for (size_t position = from; position <= text.size(); ++position) {
        // A match that starts here has the lowest priority.
        if (!match) {
            run.add(current, Run::Thread{.instruction = 0, .matchStart = position}, position);
        }
        if (current.empty() && match) {
            break;
        }
        next.clear();
        for (const auto &thread : current) {
            const Instruction &instruction = program_[thread.instruction];
            if (instruction.operation == Operation::Accept) {
                Match found{.whole = {.begin = thread.matchStart, .end = position}, .group = std::nullopt};
                if (thread.groupStart != Run::Unset && thread.groupEnd != Run::Unset) {
                    found.group = Span{.begin = thread.groupStart, .end = thread.groupEnd};
                }
                match = found;
                // The threads after this one have a lower priority.
                break;
            }
            if (position < text.size() && Run::consumes(instruction, text[position])) {
                Run::Thread advanced = thread;
                ++advanced.instruction;
                run.add(next, advanced, position + 1);
            }
        }
        current.swap(next);
    }
    return match;
}

bool PatternRegex::matchesAt(const std::u32string &text, Span target) const {
    Run run{.program = program_, .text = text, .target = target};
    std::vector<Run::Thread> current;
    std::vector<Run::Thread> next;
    for (size_t position = 0; position <= text.size(); ++position) {
        if (position <= target.begin) {
            run.add(current, Run::Thread{.instruction = 0, .matchStart = position}, position);
        }
        if (current.empty() && position > target.begin) {
            break;
        }
        next.clear();
        for (const auto &thread : current) {
            const Instruction &instruction = program_[thread.instruction];
            if (instruction.operation == Operation::Accept) {
                Span acted = groupCount_ == 0 ? Span{.begin = thread.matchStart, .end = position}
                                              : Span{.begin = thread.groupStart, .end = thread.groupEnd};
                if (acted == target) {
                    return true;
                }
            } else if (position < text.size() && Run::consumes(instruction, text[position])) {
                Run::Thread advanced = thread;
                ++advanced.instruction;
                run.add(next, advanced, position + 1);
            }
        }
        current.swap(next);
    }
    return false;
}

std::u32string decodeUtf8(llvm::StringRef text, std::vector<size_t> *byteOffsets) {
    std::u32string result;
    size_t index = 0;
    while (index < text.size()) {
        auto lead = static_cast<unsigned char>(text[index]);
        unsigned length = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
        char32_t character = length == 1 ? lead : lead & (0x3F >> (length - 1));
        unsigned read = 1;
        while (read < length && index + read < text.size() &&
               (static_cast<unsigned char>(text[index + read]) & 0xC0) == 0x80) {
            character = (character << 6) | (static_cast<unsigned char>(text[index + read]) & 0x3F);
            ++read;
        }
        if (read != length) {
            character = lead;
            read = 1;
        }
        if (byteOffsets) {
            byteOffsets->push_back(index);
        }
        result.push_back(character);
        index += read;
    }
    if (byteOffsets) {
        byteOffsets->push_back(text.size());
    }
    return result;
}

} // namespace riktig
