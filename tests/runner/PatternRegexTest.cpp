// The regular expressions of `selectionPattern`: what they match, and which are refused.
#include "PatternRegex.h"

#include "llvm/Support/raw_ostream.h"

#include <string>
#include <vector>

using namespace riktig;

namespace {

int failures = 0;

// The group of the first match, or the whole match without a group; "none" or "invalid".
std::string firstMatch(const std::string &pattern, const std::string &text) {
    auto regex = PatternRegex::compile(pattern);
    if (!regex) {
        llvm::consumeError(regex.takeError());
        return "invalid";
    }
    auto match = regex->find(decodeUtf8(text), 0);
    if (!match) {
        return "none";
    }
    auto span = match->group.value_or(match->whole);
    std::vector<size_t> offsets;
    decodeUtf8(text, &offsets);
    return std::to_string(span.begin) + ":" + text.substr(offsets[span.begin], offsets[span.end] - offsets[span.begin]);
}

void expect(const std::string &pattern, const std::string &text, const std::string &expected) {
    auto actual = firstMatch(pattern, text);
    if (actual != expected) {
        llvm::errs() << "`" << pattern << "` on `" << text << "`: expected " << expected << ", got " << actual << "\n";
        ++failures;
    }
}

} // namespace

int main() {
    expect("count", "int count;", "4:count");
    expect("var (count) = 0;", "var count = 1; var count = 0;", "19:count");
    expect("int.*;", "int a;\nint b;", "0:int a;\nint b;");
    expect("int.*?;", "int a;\nint b;", "0:int a;");
    expect("^b$", "a\nb\nc", "2:b");
    expect("\\Ab", "a\nb", "none");
    expect("b\\z", "b\nb", "2:b");
    expect("a|bc|d", "xbc", "1:bc");
    expect("(?:ab)+c", "ababc", "0:ababc");
    expect("a{2,3}", "aaaa", "0:aaa");
    expect("a{2}b", "aab", "0:aab");
    expect("f\\(\\) \\{", "f() {", "0:f() {");
    expect("{ return", "{ return", "0:{ return");
    expect("[a-c_]+", "xx_cab", "2:_cab");
    expect("[^\\s;]+", "  value;", "2:value");
    expect("\\bint\\b", "print int", "6:int");
    expect("\\d+\\.\\d+", "x = 0.25;", "4:0.25");
    expect("(.)x", "\xC3\xA5x", "0:\xC3\xA5");
    expect("(a*)*b", "aaab", "0:aaa");
    expect("(a|ab)c", "abc", "0:ab");
    // A pattern that makes a backtracking engine take forever, or run out of stack.
    expect("(?:a|a)*b", std::string(100000, 'a'), "none");

    for (const char *invalid :
         {"(a)(b)", "(a", "a)", "[a", "*a", "a\\", "(?=a)", "(?<n>a)", "\\1", "a{3,2}", "a{100000}", "\\q"}) {
        expect(invalid, "a", "invalid");
    }

    auto regex = PatternRegex::compile("a(a)");
    if (!regex->matchesAt(decodeUtf8("aaaa"), {.begin = 2, .end = 3}) ||
        regex->matchesAt(decodeUtf8("aaaa"), {.begin = 0, .end = 1})) {
        llvm::errs() << "matchesAt does not find the match whose group is at the target\n";
        ++failures;
    }
    return failures == 0 ? 0 : 1;
}
