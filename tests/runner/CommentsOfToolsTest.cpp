// Compares the comments that the tool recognizes with the tables of docs/change-comment.md.
// Usage: riktig-cpp-comments-of-tools-test <docs/change-comment.md>

#include "CommentsOfTools.h"
#include "CaseFiles.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/raw_ostream.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace riktig;
using riktig::cases::Failure;

namespace {

// The comment and what reads it, from each row of the table below the heading.
std::vector<std::pair<std::string, std::string>> tableBelow(llvm::StringRef page, llvm::StringRef heading) {
    auto section = page.split(("\n## " + heading + "\n").str()).second.split("\n## ").first;
    llvm::SmallVector<llvm::StringRef> lines;
    section.split(lines, '\n');
    std::vector<std::pair<std::string, std::string>> rows;
    for (auto line : lines) {
        if (line.starts_with("| `")) {
            auto [comment, rest] = line.drop_front(3).split("` | ");
            rows.emplace_back(comment.str(), rest.split(" | ").first.str());
        }
    }
    if (rows.empty()) {
        throw Failure{("No table below " + heading).str()};
    }
    return rows;
}

void expect(bool holds, const std::string &message) {
    if (!holds) {
        throw Failure{message};
    }
}

void checkAgainst(const std::string &page) {
    std::set<std::string> documented;
    for (const auto &[comment, tool] : tableBelow(page, "Comments that other tools read")) {
        expect(toolThatReads(comment) == tool, comment + " is read by " + toolThatReads(comment).value_or("nothing"));
        documented.insert(tool);
    }
    for (const auto &tool : toolsThatReadComments()) {
        expect(documented.contains(tool), "No comment is documented for " + tool);
    }
    for (const auto &[comment, generator] : tableBelow(page, "Comments that programs make code of")) {
        expect(codeGeneratorThatReads(comment, "#include \"Order.generated.h\"\n").has_value(),
               comment + " is not recognized");
    }
    for (const char *comment :
         {"// why // NOLINT", "/** Adds. NOLINTNEXTLINE */", "/* see\n * clang-format off */", "// Falls Through."}) {
        expect(toolThatReads(comment).has_value(), std::string(comment) + " is not recognized");
    }
    for (const char *comment :
         {"// TODO: sort them", "// fall back to the default", "// the language of the user", "/** {@link Order} */",
          "/* a = b */", "//======", "// a set {{1, 2}, {3}}", "/** Adds. @param a the first */", "/* <none> */",
          "///< in metres", "// linting", "// vi is an editor"}) {
        expect(!toolThatReads(comment) && !codeGeneratorThatReads(comment, "#include \"order.h\"\n"),
               std::string(comment) + " is recognized");
    }
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        llvm::errs() << "Usage: riktig-cpp-comments-of-tools-test <docs/change-comment.md>\n";
        return 2;
    }
    try {
        checkAgainst(cases::readFile(argv[1]));
    } catch (const Failure &failure) {
        llvm::errs() << failure.message << "\n";
        return 1;
    }
    return 0;
}
