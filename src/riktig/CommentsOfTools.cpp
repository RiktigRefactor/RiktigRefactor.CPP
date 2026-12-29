#include "CommentsOfTools.h"

#include "PatternRegex.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/ErrorHandling.h"

#include <array>

namespace riktig {

namespace {

enum class LetterCase { Matters, Ignored };

struct Tool {
    std::string name;
    LetterCase letterCase;
    PatternRegex pattern; // in lower case where the case is ignored
};

PatternRegex compiled(const std::string &pattern) {
    auto regex = PatternRegex::compile(pattern);
    if (!regex) {
        llvm::report_fatal_error(regex.takeError());
    }
    return std::move(*regex);
}

bool matches(const PatternRegex &pattern, llvm::StringRef text) {
    return pattern.find(decodeUtf8(text), 0).has_value();
}

const std::vector<Tool> &tools() {
    // What a comment starts with, also inside another one.
    const std::string sign = R"((?:/[/*][/*!<]*\s*))";
    using enum LetterCase;
    static const std::vector<Tool> all = {
        {
            .name = "a linter",
            .letterCase = Matters,
            .pattern = compiled(
                R"(\bNOLINT(?:NEXTLINE|BEGIN|END)?\b|\bIWYU pragma:|\bcppcheck-suppress)"
                R"(|//-V(?:\d|::)|//V_EXCLUDE_PATH\b|\bcoverity\s*\[|\bcodechecker_[a-z]+)"
                R"(|\bNOSONAR\b|\bskipcq\b|/[/*]lint\s|\bReSharper (?:disable|restore|enable)\b|\bnoinspection\b)"
                R"(|@suppress\(|\bLINT\.(?:IfChange|ThenChange)\b)"
                R"(|/\*\s*[A-Za-z_]\w*\s*=\s*\*/|\bNOTREACHED\b)"),
        },
        {
            .name = "a compiler that warns",
            .letterCase = Ignored,
            .pattern = compiled(R"(\bfalls?[ \t-]*thr(?:u|ough))"),
        },
        {
            .name = "a formatter",
            .letterCase = Ignored,
            .pattern =
                compiled(R"(\bclang-format (?:off|on)\b|\*indent-(?:off|on)\*|\*nopad\*|@formatter:(?:off|on)\b)"),
        },
        {
            .name = "a coverage tool",
            .letterCase = Matters,
            .pattern = compiled(R"(\b(?:LCOV|GCOV|GCOVR)_(?:EXCL|UNREACHABLE)_[A-Z]|\bpragma: no cover\b)"),
        },
        {
            .name = "a security scanner",
            .letterCase = Ignored,
            .pattern = compiled(R"(\bnosemgrep\b|\bgitleaks:allow\b|\bpragma:\s*allowlist\b|\b(?:lgtm|codeql)\s*\[)"
                                R"(|\b(?:flawfinder|rats|its4):)"),
        },
        {
            .name = "a spelling checker",
            .letterCase = Ignored,
            .pattern = compiled(R"(\b(?:cspell|spell-?checker)\s*:|\bcodespell:ignore\b)"),
        },
        {.name = "a license scanner", .letterCase = Matters, .pattern = compiled(R"(\bSPDX-[A-Z])")},
        {
            .name = "a documentation tool",
            .letterCase = Matters,
            .pattern = compiled(sign + R"((?:begin-snippet\b|end-snippet\b|</?snippet))"
                                       R"(|[@\\][{}]|[@\\](?:end)?cond\b|//!\s*\[[^\]\n]+\]\s*(?:\n|\z))"
                                       R"(|\[(?:START|END) \w+\]|\b(?:tag|end)::[^\s\[\]]+\[\])"),
        },
        {
            .name = "a code generator",
            .letterCase = Matters,
            .pattern =
                compiled(R"(@@protoc_insertion_point\b|@generated\b|\bUSER CODE (?:BEGIN|END)\b|\{\{AFX_|\}\}AFX_)"),
        },
        {.name = "a translation tool", .letterCase = Matters, .pattern = compiled(R"(//[:=~%](?:\s|$))")},
        {
            .name = "a test runner",
            .letterCase = Matters,
            .pattern = compiled(sign + R"((?:RUN|XFAIL|CHECK(?:-[A-Z]+)*):)"
                                       R"(|\bexpected-(?:error|warning|note|remark|no-diagnostics)\b)"),
        },
        {
            .name = "an editor",
            .letterCase = Ignored,
            .pattern = compiled(
                sign + R"((?:-\*-[^\n]*-\*-|vim?:\s*(?:set?\b|\w+=)|language\s*=))"
                       R"(|/[/*]\s*#?(?:end)?region\b|/[/*]\s*#?pragma mark\b|(?:\{\{\{|\}\}\})\d?\s*(?:\n|\*/|\z))"),
        },
    };
    return all;
}

} // namespace

std::optional<std::string> toolThatReads(llvm::StringRef comment) {
    auto lowerCase = comment.lower();
    for (const auto &tool : tools()) {
        if (matches(tool.pattern, tool.letterCase == LetterCase::Ignored ? llvm::StringRef(lowerCase) : comment)) {
            return tool.name;
        }
    }
    return std::nullopt;
}

std::vector<std::string> toolsThatReadComments() {
    std::vector<std::string> names;
    for (const auto &tool : tools()) {
        names.push_back(tool.name);
    }
    return names;
}

std::optional<std::string> codeGeneratorThatReads(llvm::StringRef comment, llvm::StringRef fileText) {
    static const PatternRegex markOfMkenums = compiled(R"(\A/\*<[^\n]*>\s*\*/\z)");
    static const PatternRegex includeOfUnreal = compiled(R"(^[ \t]*#[ \t]*include[ \t]*"[^"\n]*\.generated\.h")");
    if (matches(markOfMkenums, comment)) {
        return "glib-mkenums, which writes the names of enumerators";
    }
    if (fileText.contains(".generated.h") && matches(includeOfUnreal, fileText)) {
        return "the Unreal Header Tool, which writes tooltips";
    }
    return std::nullopt;
}

} // namespace riktig
