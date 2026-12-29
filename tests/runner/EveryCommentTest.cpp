// Removes and replaces every comment of the test cases' inputs, and compares the code before and after in other ways
// than the refactorings do: with a tokenizer of its own, and with the output of clang's preprocessor.
// Usage: riktig-cpp-every-comment-test <directory of the cases>

#include "CaseFiles.h"
#include "CommentEdit.h"

#include "clang/Basic/LangOptions.h"
#include "clang/Basic/LangStandard.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/TargetParser/Triple.h"

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace riktig;
using namespace riktig::cases;
namespace fs = llvm::sys::fs;

namespace {

constexpr size_t LeastAccepted = 1400;

// Nothing stands for Remove Comment.
const std::vector<std::optional<std::string>> newTexts{
    std::nullopt, "// a",      "// a\n  // b", "/* a */", "/* a\n   b */", "/// a",    "/**\n * a\n */",
    "// a */ b",  "/* a */ b", "// a \\",      "/* a",    "#endif",        "// a ??/", "/* a\n#endif\n*/",
};

using Program = std::map<std::string, std::string>; // the text of each file

std::string withoutLineSplices(llvm::StringRef text) {
    std::string result;
    for (size_t index = 0; index < text.size(); ++index) {
        auto rest = text.substr(index);
        if (rest.starts_with("\\\r\n")) {
            index += 2;
        } else if (rest.starts_with("\\\n")) {
            index += 1;
        } else {
            result += text[index];
        }
    }
    return result;
}

// The tokens, with a `\n` where a directive ends.
std::vector<std::string> tokensOf(llvm::StringRef source) {
    static const std::array operators{"<=>", "<<=", ">>=", "...", "->*", "++", "--", "&&", "||", "==", "!=",
                                      "<=",  ">=",  "+=",  "-=",  "*=",  "/=", "&=", "|=", "^=", "%=", "<<",
                                      ">>",  "->",  "::",  "##",  ".*",  "<:", ":>", "<%", "%>", "%:"};
    std::string text = withoutLineSplices(source);
    std::vector<std::string> tokens;
    bool isAtLineStart = true;
    bool isInDirective = false;
    size_t at = 0;
    auto take = [&](size_t length) {
        tokens.push_back(text.substr(at, length));
        at += tokens.back().size();
        isAtLineStart = false;
    };
    auto endOfLiteral = [&](size_t quote) {
        size_t end = quote + 1;
        while (end < text.size() && text[end] != text[quote] && text[end] != '\n') {
            end += text[end] == '\\' ? 2 : 1;
        }
        return end + 1;
    };
    while (at < text.size()) {
        auto rest = llvm::StringRef(text).substr(at);
        char first = rest.front();
        if (first == '\n') {
            if (isInDirective) {
                tokens.emplace_back("\n");
            }
            isInDirective = false;
            isAtLineStart = true;
            ++at;
        } else if (llvm::isSpace(first)) {
            ++at;
        } else if (rest.starts_with("//")) {
            at += std::min(rest.find('\n'), rest.size());
        } else if (rest.starts_with("/*")) {
            auto end = rest.find("*/", 2);
            at += end == llvm::StringRef::npos ? rest.size() : end + 2;
        } else if (rest.starts_with("R\"")) {
            auto delimiter = ")" + rest.slice(2, rest.find('(')).str() + "\"";
            auto end = rest.find(delimiter);
            take(end == llvm::StringRef::npos ? rest.size() : end + delimiter.size());
        } else if (first == '"' || first == '\'') {
            take(endOfLiteral(at) - at);
        } else if (llvm::isAlnum(first) || first == '_') {
            size_t length = 1;
            while (length < rest.size() && (llvm::isAlnum(rest[length]) || rest[length] == '_' || rest[length] == '.' ||
                                            (rest[length] == '\'' && llvm::isDigit(first)))) {
                ++length;
            }
            // `R` is a part of a raw string.
            bool isPrefix = rest.substr(length - 1).starts_with("R\"") && length > 1;
            take(isPrefix ? length - 1 : length);
        } else {
            isInDirective = isInDirective || (isAtLineStart && (first == '#' || rest.starts_with("%:")));
            auto known = llvm::find_if(operators, [&](llvm::StringRef name) { return rest.starts_with(name); });
            take(known == operators.end() ? 1 : llvm::StringRef(*known).size());
        }
    }
    return tokens;
}

clang::LangOptions languageOf(clang::LangStandard::Kind standard) {
    clang::LangOptions options;
    std::vector<std::string> includes;
    clang::LangOptions::setLangDefaults(options, clang::Language::CXX,
                                        llvm::Triple(llvm::sys::getDefaultTargetTriple()), includes, standard);
    return options;
}

// What clang's preprocessor makes of each source file, with the same number for every line.
std::string preprocessed(const Program &program, const std::string &languageStandard) {
    llvm::SmallString<256> directory;
    if (fs::createUniqueDirectory("riktig-every-comment", directory)) {
        throw Failure{"Cannot create a temporary directory"};
    }
    for (const auto &[file, text] : program) {
        writeFile((directory + "/" + file).str(), text);
    }
    std::string result;
    auto output = (directory + "/output").str();
    for (const auto &[file, text] : program) {
        if (!llvm::StringRef(file).ends_with(".cpp")) {
            continue;
        }
        auto source = (directory + "/" + file).str();
        std::string standard = "-std=" + languageStandard;
        std::array<llvm::StringRef, 10> arguments{RIKTIG_TEST_CXX, standard,          "-E", "-P",   "-w",
                                                  "-D__LINE__=1",  "-D__FILE__=\"\"", "-o", output, source};
        std::array<std::optional<llvm::StringRef>, 3> redirects{"", "", ""};
        int exitCode = llvm::sys::ExecuteAndWait(RIKTIG_TEST_CXX, arguments, std::nullopt, redirects);
        result += file + " " + std::to_string(exitCode) + "\n";
        for (const auto &token : tokensOf(exitCode == 0 ? readFile(output) : "")) {
            result += token + "\n";
        }
    }
    fs::remove_directories(directory);
    return result;
}

bool isDefinedAsMacro(const Program &program, llvm::StringRef name) {
    return name == "assert" || llvm::any_of(program, [&](const auto &file) {
               return llvm::StringRef(file.second).contains("define " + name.str());
           });
}

class EveryComment {
  public:
    EveryComment(std::string name, Program program, std::string languageStandard)
        : name_(std::move(name)), program_(std::move(program)), languageStandard_(std::move(languageStandard)) {}

    // Gives every comment one of the new texts, a different one each time that `first` is another number.
    void replaceAll(size_t first) {
        Program edited = program_;
        size_t accepted = 0;
        for (auto &[file, text] : edited) {
            const auto tokens = tokensOf(text);
            size_t choice = first;
            // From the last to the first, so that the others stay where they are.
            auto comments = commentsOf(text);
            for (const auto &comment : llvm::reverse(comments)) {
                const auto &newText = newTexts[choice++ % newTexts.size()];
                auto plan = planCommentEdit(fileOf(text), {.begin = comment.begin, .end = comment.end}, newText);
                if (!plan.edit) {
                    continue;
                }
                if (tokensOf(plan.edit->fileText) != tokens) {
                    throw Failure{name_ + "/" + file + ": other tokens after " + comment.textIn(text) + " -> " +
                                  newText.value_or("(removed)")};
                }
                text = plan.edit->fileText;
                ++accepted;
            }
        }
        acceptedCount += accepted;
        if (accepted == 0) {
            return;
        }
        if (before_.empty()) {
            before_ = preprocessed(program_, languageStandard_);
        }
        if (preprocessed(edited, languageStandard_) != before_) {
            throw Failure{name_ + ": the preprocessor writes other code after the edits from " + std::to_string(first)};
        }
    }

    size_t acceptedCount = 0;

  private:
    [[nodiscard]] static std::vector<WholeComment> commentsOf(const std::string &text) {
        SourceLines lines(text);
        return wholeCommentsOf(lines, sourceTokensOf(text, languageOf(clang::LangStandard::lang_cxx20)));
    }

    [[nodiscard]] FileOfComment fileOf(const std::string &text) const {
        return {
            .text = text,
            .languages = {languageOf(clang::LangStandard::lang_cxx20)},
            .canBeMacro = [this](llvm::StringRef name) { return isDefinedAsMacro(program_, name); },
        };
    }

    std::string name_;
    Program program_;
    std::string languageStandard_;
    std::string before_;
};

void expectThatTheComparisonsSeeOtherCode() {
    bool see = tokensOf("a - -b") != tokensOf("a --b") && tokensOf("#define A 1\nb") != tokensOf("#define A 1 b") &&
               tokensOf("a/**/b") != tokensOf("ab") && tokensOf("\"a b\"") != tokensOf("\"a  b\"") &&
               tokensOf("R\"(//)\" a") != tokensOf("R\"(//)\"") && tokensOf("a // \\\nb") == tokensOf("a") &&
               preprocessed({{"a.cpp", "#define S(x) #x\nS(a b)"}}, "c++20") !=
                   preprocessed({{"a.cpp", "#define S(x) #x\nS(a.b)"}}, "c++20");
    if (!see) {
        throw Failure{"The comparisons of this test do not see that code is different"};
    }
}

size_t editEveryCommentIn(const std::string &casesDirectory) {
    size_t accepted = 0;
    for (const auto &file : listFiles(casesDirectory)) {
        llvm::StringRef name = file;
        if (!name.consume_back("/case.json")) {
            continue;
        }
        auto definition = llvm::json::parse(readFile(casesDirectory + "/" + file));
        if (!definition) {
            throw Failure{file + ": " + llvm::toString(definition.takeError())};
        }
        auto standard = definition->getAsObject()->getString("languageStandard").value_or(DefaultLanguageStandard);
        llvm::SmallString<256> directory;
        if (fs::createUniqueDirectory("riktig-every-comment-input", directory)) {
            throw Failure{"Cannot create a temporary directory"};
        }
        copyInputWithoutMarkers(casesDirectory + "/" + name.str() + "/input", std::string(directory));
        Program program;
        for (const auto &source : listFiles(std::string(directory))) {
            program[source] = readFile((directory + "/" + source).str());
        }
        fs::remove_directories(directory);
        bool hasComments = llvm::any_of(program, [](const auto &source) {
            return llvm::StringRef(source.second).contains("//") || llvm::StringRef(source.second).contains("/*");
        });
        if (!hasComments) {
            continue;
        }
        EveryComment test(name.str(), std::move(program), standard.str());
        for (size_t first = 0; first < newTexts.size(); ++first) {
            test.replaceAll(first);
        }
        accepted += test.acceptedCount;
    }
    return accepted;
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        llvm::errs() << "Usage: riktig-cpp-every-comment-test <directory of the cases>\n";
        return 2;
    }
    try {
        expectThatTheComparisonsSeeOtherCode();
        size_t accepted = editEveryCommentIn(argv[1]);
        llvm::outs() << accepted << " edits were accepted\n";
        return accepted >= LeastAccepted ? 0 : 1;
    } catch (const Failure &failure) {
        llvm::errs() << failure.message << "\n";
        return 1;
    }
}
