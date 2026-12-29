// Usage: riktig-cpp-commit-message-test <directory of the cases> <approved messages>
// Compares the commit message of some cases of every refactoring with the approved text.
// RIKTIG_WRITE_EXPECTED=1 writes the approved text from the output instead.

#include "CaseFiles.h"
#include "ReportIssue.h"

#include "llvm/ADT/SmallString.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/raw_ostream.h"

#include <cstdlib>
#include <string>

using namespace riktig;
using namespace riktig::cases;

namespace {

const char *const Cases[] = {
    "rename/basic/function-across-files",
    "rename/basic/class-with-constructor-and-destructor",
    "rename/basic/member-called-from-template",
    "rename/basic/enum-member",
    "rename/basic/lambda-capture",
    "rename/basic/local-variable",
    "rename/names-in-strings/symbol-in-another-string",
    "rename/templates/template-parameter",
    "extract-iife/tail-return/in-a-lambda",
    "extract-method/member/destructor-defined-out-of-class",
    "extract-method/member/uses-this",
    "extract-method/member/return-type-hidden-in-the-class",
    "extract-method/name/parameter-type-hidden-in-the-namespace",
    "make-method-static/basic/receiver-name-option",
    "make-method-static/basic/header-and-out-of-line-definition",
    "move-static-member/basic/static-method-to-class",
    "move-static-member/basic/namespace-function",
    "convert-to-instance-method/basic/receiver-second-parameter",
    "extract-object-from-arguments/basic/header-declaration-and-recursive-call",
    "return-from-each-branch/basic/documentation-example",
    "extract-variable/basic/inside-lambda-body",
    "extract-constant/placement/member-function",
    "extract-constant/placement/namespace-and-lambda",
    "replace-parameter-with-value/members/static-member-function",
    "inline-function/basic/static-member",
    "replace-duplicate-method/basic/header-and-source",
    "replace-duplicate-method/basic/cursor-on-call",
    "remove-dead-assignment/basic/documentation-example",
    "inline-variable/basic/comment-above-declaration-kept",
    "remove-unused-include/basic/unused-standard-header",
    "remove-unused-include/basic/unused-header",
    "introduce-guard-clause/basic/pointer-gets-leading-not",
    "unroll-loop/basic/range-for-literals",
    "change-comment/basic/run-of-line-comments",
    "change-comment/basic/old-comment-that-a-tool-reads",
    "change-comment/basic/doxygen-comment-after-a-member",
    "change-comment/directives/after-endif",
    "remove-comment/basic/doxygen-comment",
    "remove-comment/commit-message/attribute-and-template-below",
    "remove-comment/commit-message/inside-a-namespace",
};

std::string messageOf(const std::string &caseDirectory, const std::string &refactoring) {
    llvm::SmallString<256> temporary;
    if (llvm::sys::fs::createUniqueDirectory("riktig-message", temporary)) {
        throw Failure{"Cannot create a temporary directory"};
    }
    std::string workspace(temporary);
    auto markers = copyInputWithoutMarkers(caseDirectory + "/input", workspace);
    writeCompileCommands(workspace, DefaultLanguageStandard);
    auto definition = llvm::json::parse(readFile(caseDirectory + "/case.json"));
    if (!definition) {
        throw Failure{llvm::toString(definition.takeError())};
    }
    const auto *options = definition->getAsObject()->getObject("options");
    auto request = requestOf(refactoring, options ? *options : llvm::json::Object{}, markers, workspace);
    request.withCommitMessage = true;
    auto outcome = runRequest(request);
    llvm::sys::fs::remove_directories(temporary);
    if (!outcome) {
        throw Failure{llvm::toString(outcome.takeError())};
    }
    return outcome->result.commit ? outcome->result.commit->text() : describeRefusal(outcome->result) + "\n";
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 3) {
        llvm::errs() << "Usage: riktig-cpp-commit-message-test <directory of the cases> <approved messages>\n";
        return 2;
    }
    std::string actual;
    try {
        for (llvm::StringRef name : Cases) {
            auto message = messageOf(argv[1] + ("/" + name).str(), name.split('/').first.str());
            auto version = message.rfind(currentEnvironment().toolVersion);
            if (version != std::string::npos) {
                message.replace(version, currentEnvironment().toolVersion.size(), "VERSION");
            }
            actual += ("=== " + name + "\n" + message + "\n").str();
        }
    } catch (const Failure &failure) {
        llvm::errs() << failure.message << "\n";
        return 1;
    }
    if (std::getenv("RIKTIG_WRITE_EXPECTED")) {
        writeFile(argv[2], actual);
        return 0;
    }
    if (actual != readFile(argv[2])) {
        llvm::errs() << "The messages differ from " << argv[2] << ". Actual:\n" << actual;
        return 1;
    }
    return 0;
}
