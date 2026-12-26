// Runs one test case in the format of the specification's test-case-format.md.
// Usage: riktig-cpp-case-runner <case directory>
// RIKTIG_WRITE_EXPECTED=1 writes the expected/ directory from the output instead of comparing with it.
// RIKTIG_KEEP_TEMP=1 keeps the temporary directory for inspection.

#include "CaseFiles.h"
#include "ExtractConstant.h"
#include "ExtractVariable.h"
#include "InlineFunction.h"
#include "InlineVariable.h"
#include "IntroduceGuardClause.h"
#include "Naive.h"
#include "Refactorings.h"
#include "RemoveDeadAssignment.h"
#include "RemoveUnusedInclude.h"
#include "Rename.h"
#include "ReplaceDuplicateMethod.h"
#include "ReplaceParameterWithValue.h"
#include "Results.h"
#include "ReturnFromEachBranch.h"
#include "SourceText.h"
#include "UnrollLoop.h"
#include "Workspace.h"

#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"

#include <cstdlib>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace riktig;
using namespace riktig::cases;
using llvm::json::Object;
namespace fs = llvm::sys::fs;
namespace path = llvm::sys::path;

namespace {

struct CaseDefinition {
    std::string refactoring;
    llvm::json::Object options;
    std::optional<std::string> refuse;
    bool naiveShouldFail = false;
    std::string languageStandard = DefaultLanguageStandard;
    Compiler compiler = Compiler::Clang;
    std::vector<std::string> warnings;
    std::vector<CompileEntry> commands; // empty: each .cpp file once
    std::vector<std::string> linkArguments;
};

// Thrown when the machine lacks what the case needs, such as a compiler.
struct Skipped {
    std::string message;
};

constexpr int ExitSkipped = 77;

CaseDefinition readCase(const std::string &caseDirectory) {
    auto text = readFile(caseDirectory + "/case.json");
    auto parsed = llvm::json::parse(text);
    if (!parsed) {
        throw Failure{"case.json is not valid JSON: " + llvm::toString(parsed.takeError())};
    }
    auto *object = parsed->getAsObject();
    if (!object) {
        throw Failure{"case.json must hold an object"};
    }
    CaseDefinition definition;
    llvm::SmallVector<llvm::StringRef> components(path::begin(caseDirectory), path::end(caseDirectory));
    for (size_t index = 0; index + 1 < components.size(); ++index) {
        if (components[index] == "cases") {
            definition.refactoring = components[index + 1].str();
        }
    }
    if (auto *options = object->getObject("options")) {
        definition.options = *options;
    }
    if (auto refuse = object->getString("refuse")) {
        definition.refuse = refuse->str();
    }
    definition.naiveShouldFail = object->getBoolean("naiveShouldFail").value_or(false);
    if (auto languageStandard = object->getString("languageStandard")) {
        definition.languageStandard = languageStandard->str();
    }
    if (auto *warnings = object->getArray("warnings")) {
        for (const auto &warning : *warnings) {
            definition.warnings.push_back(warning.getAsString().value_or("").str());
        }
    }
    if (auto compiler = object->getString("compiler")) {
        if (*compiler != "gcc") {
            throw Failure{"`compiler` in case.json can only be `gcc`"};
        }
        definition.compiler = Compiler::Gcc;
    }
    if (auto lookup = object->getString("dynamicSymbols")) {
#ifdef _WIN32
        if (*lookup == "dlsym") {
            throw Skipped{"The case needs `dlsym`, which Windows does not have"};
        }
#else
        definition.linkArguments.push_back("-rdynamic");
#endif
    }
    if (auto *commands = object->getArray("commands")) {
        for (const auto &command : *commands) {
            const auto *entry = command.getAsObject();
            auto file = entry ? entry->getString("file") : std::nullopt;
            if (!file) {
                throw Failure{"Each of the `commands` in case.json has a `file`"};
            }
            CompileEntry compiled{.file = file->str(), .arguments = {}};
            if (const auto *arguments = entry->getArray("arguments")) {
                for (const auto &argument : *arguments) {
                    compiled.arguments.push_back(argument.getAsString().value_or("").str());
                }
            }
            definition.commands.push_back(std::move(compiled));
        }
    }
    auto *spec = object->getArray("spec");
    if (!spec || spec->empty()) {
        throw Failure{"case.json must cite the C++ standard sections it covers in `spec`"};
    }
    return definition;
}

RefactoringResult renameNaively(const Workspace &workspace, const CaseDefinition &definition, const Markers &markers,
                                const std::string &workspaceDirectory) {
    auto newName = definition.options.getString("newName");
    if (!newName) {
        throw Failure{"A rename case needs options.newName"};
    }
    auto text = readFile(workspaceDirectory + "/" + markers.file);
    RenameRequest request{markers.file, positionOfOffset(text, markers.start), newName->str(), /*experimental=*/true};
    return naiveRename(workspace, request);
}

RefactoringResult runNaively(const CaseDefinition &definition, const Markers &markers,
                             const std::string &workspaceDirectory) {
    auto workspace = Workspace::load(workspaceDirectory);
    if (!workspace) {
        throw Failure{llvm::toString(workspace.takeError())};
    }
    if (definition.refactoring == "rename") {
        return renameNaively(*workspace, definition, markers, workspaceDirectory);
    }
    if (definition.refactoring == "extract-iife") {
        auto text = readFile(workspaceDirectory + "/" + markers.file);
        ExtractIifeRequest request{markers.file, positionOfOffset(text, markers.start),
                                   positionOfOffset(text, markers.end), /*experimental=*/true};
        return naiveExtractIife(*workspace, request);
    }
    if (definition.refactoring == "extract-method") {
        auto newName = definition.options.getString("newName");
        if (!newName) {
            throw Failure{"An extract-method case needs options.newName"};
        }
        auto text = readFile(workspaceDirectory + "/" + markers.file);
        ExtractMethodRequest request{markers.file, positionOfOffset(text, markers.start),
                                     positionOfOffset(text, markers.end), newName->str(), /*experimental=*/true};
        return naiveExtractMethod(*workspace, request);
    }
    auto text = readFile(workspaceDirectory + "/" + markers.file);
    auto cursor = positionOfOffset(text, markers.start);
    if (definition.refactoring == "make-method-static") {
        MakeMethodStaticRequest request{markers.file, cursor};
        request.experimental = true;
        if (auto receiverName = definition.options.getString("receiverName")) {
            request.receiverName = receiverName->str();
        }
        if (auto pass = definition.options.getString("pass")) {
            request.pass = pass->str();
        }
        return naiveMakeMethodStatic(*workspace, request);
    }
    if (definition.refactoring == "move-static-member") {
        auto target = definition.options.getString("target");
        if (!target) {
            throw Failure{"A move-static-member case needs options.target"};
        }
        MoveStaticMemberRequest request{markers.file, cursor, target->str(), /*experimental=*/true};
        return naiveMoveStaticMember(*workspace, request);
    }
    if (definition.refactoring == "convert-to-instance-method") {
        auto receiver = definition.options.getString("receiver");
        if (!receiver) {
            throw Failure{"A convert-to-instance-method case needs options.receiver"};
        }
        ConvertToInstanceMethodRequest request{markers.file, cursor, receiver->str(), /*experimental=*/true};
        return naiveConvertToInstanceMethod(*workspace, request);
    }
    if (definition.refactoring == "extract-object-from-arguments") {
        auto typeName = definition.options.getString("typeName");
        auto *parameters = definition.options.getArray("parameters");
        if (!typeName || !parameters) {
            throw Failure{"An extract-object-from-arguments case needs options.parameters and options.typeName"};
        }
        ExtractObjectFromArgumentsRequest request{markers.file, cursor, {}, typeName->str(), "", /*experimental=*/true};
        for (const auto &parameter : *parameters) {
            if (auto name = parameter.getAsString()) {
                request.parameters.push_back(name->str());
            }
        }
        if (auto parameterName = definition.options.getString("parameterName")) {
            request.parameterName = parameterName->str();
        }
        return naiveExtractObjectFromArguments(*workspace, request);
    }
    if (definition.refactoring == "return-from-each-branch") {
        return returnFromEachBranch(
            *workspace, ReturnFromEachBranchRequest{markers.file, cursor, /*naive=*/true, /*experimental=*/true});
    }
    if (definition.refactoring == "extract-variable") {
        auto newName = definition.options.getString("newName");
        if (!newName) {
            throw Failure{"An extract-variable case needs options.newName"};
        }
        ExtractVariableRequest request{
            markers.file,         positionOfOffset(text, markers.start), positionOfOffset(text, markers.end),
            newName->str(),
            /*naive=*/true,
            /*experimental=*/true};
        return extractVariable(*workspace, request);
    }
    if (definition.refactoring == "extract-constant") {
        auto newName = definition.options.getString("newName");
        if (!newName) {
            throw Failure{"An extract-constant case needs options.newName"};
        }
        ExtractConstantRequest request{
            markers.file,         positionOfOffset(text, markers.start), positionOfOffset(text, markers.end),
            newName->str(),
            /*naive=*/true,
            /*experimental=*/true};
        return extractConstant(*workspace, request);
    }
    if (definition.refactoring == "replace-parameter-with-value") {
        return replaceParameterWithValue(
            *workspace, ReplaceParameterWithValueRequest{markers.file, cursor, /*naive=*/true, /*experimental=*/true});
    }
    if (definition.refactoring == "inline-function") {
        return inlineFunction(*workspace,
                              InlineFunctionRequest{markers.file, cursor, /*naive=*/true, /*experimental=*/true});
    }
    if (definition.refactoring == "replace-duplicate-method") {
        if (!markers.keepFile) {
            throw Failure{"A replace-duplicate-method case needs a /*keep:|*/ marker"};
        }
        auto keepText = readFile(workspaceDirectory + "/" + *markers.keepFile);
        ReplaceDuplicateMethodRequest request{
            markers.file,         cursor, *markers.keepFile, positionOfOffset(keepText, markers.keep), /*naive=*/true,
            /*experimental=*/true};
        return replaceDuplicateMethod(*workspace, request);
    }
    if (definition.refactoring == "unroll-loop") {
        return unrollLoop(*workspace, UnrollLoopRequest{markers.file, cursor, /*naive=*/true, /*experimental=*/true});
    }
    if (definition.refactoring == "remove-dead-assignment") {
        return removeDeadAssignment(
            *workspace, RemoveDeadAssignmentRequest{markers.file, cursor, /*naive=*/true, /*experimental=*/true});
    }
    if (definition.refactoring == "inline-variable") {
        return inlineVariable(*workspace,
                              InlineVariableRequest{markers.file, cursor, /*naive=*/true, /*experimental=*/true});
    }
    if (definition.refactoring == "remove-unused-include") {
        return removeUnusedInclude(
            *workspace, RemoveUnusedIncludeRequest{markers.file, cursor, /*naive=*/true, /*experimental=*/true});
    }
    if (definition.refactoring == "introduce-guard-clause") {
        return introduceGuardClause(
            *workspace, IntroduceGuardClauseRequest{markers.file, cursor, /*naive=*/true, /*experimental=*/true});
    }
    throw Failure{"Unknown refactoring " + definition.refactoring};
}

Object position(const std::string &text, unsigned offset) {
    auto at = positionOfOffset(text, offset);
    return Object{{"line", at.line}, {"column", at.column}};
}

// As the command line and the MCP server run it.
RefactoringResult runRefactoring(const CaseDefinition &definition, const Markers &markers,
                                 const std::string &workspaceDirectory) {
    const auto *refactoring = findRefactoring(definition.refactoring);
    if (!refactoring) {
        throw Failure{"Unknown refactoring " + definition.refactoring};
    }
    auto text = readFile(workspaceDirectory + "/" + markers.file);
    Request request{
        .refactoring = definition.refactoring,
        .workspace = workspaceDirectory,
        .location = {.file = markers.file,
                     .start = positionOfOffset(text, markers.start),
                     .end = std::nullopt,
                     .selectionPattern = std::nullopt},
        .options = definition.options,
    };
    if (refactoring->location == LocationKind::Range) {
        request.location.end = positionOfOffset(text, markers.end);
    }
    request.options["experimental"] = true;
    if (markers.keepFile) {
        auto keepText = readFile(workspaceDirectory + "/" + *markers.keepFile);
        request.options["keep"] = Object{{"file", *markers.keepFile}, {"start", position(keepText, markers.keep)}};
    }
    auto outcome = runRequest(request);
    if (!outcome) {
        throw Failure{llvm::toString(outcome.takeError())};
    }
    return std::move(outcome->result);
}

// mdsnippets markers only choose what the documentation shows, and expected/ may place them around different lines.
std::string readWithoutSnippetMarkerLines(const std::string &file) {
    auto text = readFile(file);
    std::string kept;
    llvm::StringRef rest = text;
    while (!rest.empty()) {
        auto length = std::min(rest.find('\n'), rest.size() - 1) + 1;
        auto line = rest.take_front(length);
        rest = rest.drop_front(length);
        auto content = line.trim();
        if (!content.starts_with("// begin-snippet:") && content != "// end-snippet") {
            kept += line;
        }
    }
    return kept;
}

void compareWithExpected(const std::string &outputDirectory, const std::string &expectedDirectory) {
    std::vector<std::string> outputFiles;
    for (const auto &file : listFiles(outputDirectory)) {
        if (isSourceFile(file)) {
            outputFiles.push_back(file);
        }
    }
    if (std::getenv("RIKTIG_WRITE_EXPECTED")) {
        fs::remove_directories(expectedDirectory);
        for (const auto &file : outputFiles) {
            writeFile(expectedDirectory + "/" + file, readWithoutSnippetMarkerLines(outputDirectory + "/" + file));
        }
        return;
    }
    if (!fs::is_directory(expectedDirectory)) {
        throw Failure{"No expected/ directory; run with RIKTIG_WRITE_EXPECTED=1 and review the output"};
    }
    if (listFiles(expectedDirectory) != outputFiles) {
        throw Failure{"expected/ does not hold the same files as the output"};
    }
    for (const auto &file : outputFiles) {
        auto actual = readWithoutSnippetMarkerLines(outputDirectory + "/" + file);
        if (actual != readWithoutSnippetMarkerLines(expectedDirectory + "/" + file)) {
            throw Failure{"Output differs from expected/" + file + ". Actual output:\n" + actual};
        }
    }
}

void runCase(const std::string &caseDirectory, const std::string &temporaryDirectory) {
    auto definition = readCase(caseDirectory);
    if (definition.compiler == Compiler::Gcc && !isGccAvailable()) {
        throw Skipped{"The case needs GCC, which CMake did not find"};
    }
    auto workspaceDirectory = temporaryDirectory + "/workspace";
    auto markers = copyInputWithoutMarkers(caseDirectory + "/input", workspaceDirectory);
    writeCompileCommands(workspaceDirectory, definition.languageStandard, definition.commands);

    auto input = buildAndRun(workspaceDirectory, definition.languageStandard, definition.compiler, definition.commands,
                             definition.linkArguments);
    if (!input.passed) {
        throw Failure{"The input program does not pass its own assertion, so the test is wrong:\n" + input.log};
    }

    auto naiveDirectory = temporaryDirectory + "/naive";
    copyInputWithoutMarkers(caseDirectory + "/input", naiveDirectory);
    writeCompileCommands(naiveDirectory, definition.languageStandard, definition.commands);

    auto result = runRefactoring(definition, markers, workspaceDirectory);
    if (definition.refuse) {
        if (result.succeeded) {
            throw Failure{"Expected refusal " + *definition.refuse + ", but the refactoring succeeded"};
        }
        if (result.reasons.empty() || result.reasons.front().code != *definition.refuse) {
            throw Failure{"Expected refusal " + *definition.refuse + ", but got " + describeRefusal(result)};
        }
        if (fs::exists(caseDirectory + "/expected")) {
            throw Failure{"A case that expects a refusal has no expected/ directory"};
        }
    } else {
        if (!result.succeeded) {
            throw Failure{"Expected success, but the refactoring refused: " + describeRefusal(result)};
        }
        std::vector<std::string> warnings;
        for (const auto &warning : result.warnings) {
            warnings.push_back(warning.code);
        }
        if (warnings != definition.warnings) {
            throw Failure{"Expected the warnings [" + llvm::join(definition.warnings, ", ") + "], but got [" +
                          llvm::join(warnings, ", ") + "]"};
        }
        applyResult(result, workspaceDirectory);
        compareWithExpected(workspaceDirectory, caseDirectory + "/expected");
        auto output = buildAndRun(workspaceDirectory, definition.languageStandard, definition.compiler,
                                  definition.commands, definition.linkArguments);
        if (!output.passed) {
            throw Failure{"CORRECTNESS BUG: the refactored program does not pass its assertion:\n" + output.log};
        }
    }

    if (definition.naiveShouldFail) {
        auto naiveResult = runNaively(definition, markers, naiveDirectory);
        if (!naiveResult.succeeded) {
            throw Failure{"The naive implementation could not run, so the case does not show that its assertion "
                          "detects the problem: " +
                          describeRefusal(naiveResult)};
        }
        applyResult(naiveResult, naiveDirectory);
        auto naive = buildAndRun(naiveDirectory, definition.languageStandard, definition.compiler, definition.commands,
                                 definition.linkArguments);
        if (naive.passed) {
            throw Failure{"The naive implementation passes this edge case, so its assertion cannot detect the "
                          "problem"};
        }
    }
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        llvm::errs() << "Usage: riktig-cpp-case-runner <case directory>\n";
        return 2;
    }
    llvm::SmallString<256> caseDirectory(argv[1]);
    fs::make_absolute(caseDirectory);
    path::remove_dots(caseDirectory, true);
    llvm::SmallString<256> temporaryDirectory;
    if (fs::createUniqueDirectory("riktig-case", temporaryDirectory)) {
        llvm::errs() << "Cannot create a temporary directory\n";
        return 2;
    }
    int status = 0;
    try {
        runCase(std::string(caseDirectory), std::string(temporaryDirectory));
        llvm::outs() << "PASS " << caseDirectory << "\n";
    } catch (const Skipped &skipped) {
        llvm::outs() << "SKIP " << caseDirectory << "\n" << skipped.message << "\n";
        status = ExitSkipped;
    } catch (const Failure &failure) {
        llvm::errs() << "FAIL " << caseDirectory << "\n" << failure.message << "\n";
        status = 1;
    }
    if (std::getenv("RIKTIG_KEEP_TEMP")) {
        llvm::outs() << "Kept " << temporaryDirectory << "\n";
    } else {
        fs::remove_directories(temporaryDirectory);
    }
    return status;
}
