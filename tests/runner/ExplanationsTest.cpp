// Every code that the tool can return has an explanation, and refusal-codes.md has no other codes.
#include "Explanations.h"
#include "Refactorings.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/raw_ostream.h"

#include <regex>
#include <set>
#include <string>

using namespace riktig;

int main(int argc, char **argv) {
    if (argc != 2) {
        llvm::errs() << "Usage: explanations-test <RefusalCodes.h>\n";
        return 2;
    }
    auto header = llvm::MemoryBuffer::getFile(argv[1]);
    if (!header) {
        llvm::errs() << "Cannot read " << argv[1] << "\n";
        return 2;
    }
    // Every code is a constant in RefusalCodes.h.
    std::string text = (*header)->getBuffer().str();
    std::regex constant(R"(=\s*"([a-z][a-z-]*)\")");
    std::set<std::string> codes;
    for (std::sregex_iterator match(text.begin(), text.end(), constant), end; match != end; ++match) {
        codes.insert((*match)[1]);
    }
    int failures = 0;
    auto fail = [&](const llvm::Twine &message) {
        llvm::errs() << message << "\n";
        ++failures;
    };
    if (codes.size() < 80) {
        fail("Only " + llvm::Twine(codes.size()) + " codes were found in the header");
    }
    for (const auto &code : codes) {
        auto explanation = explainCode(code);
        if (!explanation) {
            fail("No explanation of " + code + " in refusal-codes.md");
        } else if (explanation->meaning.empty() || explanation->nextSteps.empty() ||
                   explanation->nextSteps.front().empty()) {
            fail("The explanation of " + code + " is incomplete");
        }
    }
    for (const auto &code : explainableCodes()) {
        if (!codes.contains(code)) {
            fail("refusal-codes.md has " + code + ", which is not in RefusalCodes.h");
        }
    }
    for (const auto &refactoring : allRefactorings()) {
        for (const auto &code : refactoring.commonRefusals) {
            if (!codes.contains(code)) {
                fail(refactoring.name + " names a refusal that there is not: " + code);
            }
        }
    }
    return failures == 0 ? 0 : 1;
}
