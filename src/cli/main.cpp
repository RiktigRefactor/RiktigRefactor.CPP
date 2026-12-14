#include "ConvertToInstanceMethod.h"
#include "Doctor.h"
#include "ExtractConstant.h"
#include "ExtractIife.h"
#include "ExtractMethod.h"
#include "ExtractObjectFromArguments.h"
#include "ExtractVariable.h"
#include "InlineFunction.h"
#include "InlineVariable.h"
#include "IntroduceGuardClause.h"
#include "MakeMethodStatic.h"
#include "MoveStaticMember.h"
#include "RefusalCodes.h"
#include "RemoveDeadAssignment.h"
#include "RemoveUnusedInclude.h"
#include "Rename.h"
#include "ReplaceDuplicateMethod.h"
#include "ReplaceParameterWithValue.h"
#include "ReportIssue.h"
#include "Results.h"
#include "ReturnFromEachBranch.h"
#include "SkillText.h"
#include "UnrollLoop.h"
#include "Workspace.h"

#include "llvm/Support/FileSystem.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/raw_ostream.h"

#include <exception>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace riktig;

namespace {

constexpr int ExitSuccess = 0;
constexpr int ExitRefused = 1;
constexpr int ExitError = 2;

const char *usage = R"(Usage:
  riktig-cpp rename --workspace <compile_commands.json> --file <file> --at <line>:<column> --new-name <name> [--apply] [--json]
  riktig-cpp extract-iife --workspace <compile_commands.json> --file <file> --from <line>:<column> --to <line>:<column> [--apply] [--json]
  riktig-cpp extract-method --workspace <compile_commands.json> --file <file> --from <line>:<column> --to <line>:<column> --new-name <name> [--apply] [--json]
  riktig-cpp make-method-static --workspace <compile_commands.json> --file <file> --at <line>:<column> [--receiver-name <name>] [--apply] [--json]
  riktig-cpp move-static-member --workspace <compile_commands.json> --file <file> --at <line>:<column> --target <qualified name> [--apply] [--json]
  riktig-cpp convert-to-instance-method --workspace <compile_commands.json> --file <file> --at <line>:<column> --receiver <parameter> [--apply] [--json]
  riktig-cpp extract-object-from-arguments --workspace <compile_commands.json> --file <file> --at <line>:<column> --parameters <name>,<name>... --type-name <name> [--parameter-name <name>] [--apply] [--json]
  riktig-cpp return-from-each-branch --workspace <compile_commands.json> --file <file> --at <line>:<column> [--apply] [--json]
  riktig-cpp extract-variable --workspace <compile_commands.json> --file <file> --from <line>:<column> --to <line>:<column> --new-name <name> [--apply] [--json]
  riktig-cpp extract-constant --workspace <compile_commands.json> --file <file> --from <line>:<column> --to <line>:<column> --name <name> [--apply] [--json]
  riktig-cpp replace-parameter-with-value --workspace <compile_commands.json> --file <file> --at <line>:<column> [--apply] [--json]
  riktig-cpp inline-function --workspace <compile_commands.json> --file <file> --at <line>:<column> [--apply] [--json]
  riktig-cpp replace-duplicate-method --workspace <compile_commands.json> --file <file> --at <line>:<column> [--duplicate-file <file>] --duplicate-at <line>:<column> [--apply] [--json]
  riktig-cpp remove-dead-assignment --workspace <compile_commands.json> --file <file> --at <line>:<column> [--apply] [--json]
  riktig-cpp inline-variable --workspace <compile_commands.json> --file <file> --at <line>:<column> [--apply] [--json]
  riktig-cpp remove-unused-include --workspace <compile_commands.json> --file <file> --at <line>:<column> [--apply] [--json]
  riktig-cpp introduce-guard-clause --workspace <compile_commands.json> --file <file> --at <line>:<column> [--apply] [--json]
  riktig-cpp unroll-loop --workspace <compile_commands.json> --file <file> --at <line>:<column> [--apply] [--json]
  riktig-cpp skill
  riktig-cpp install
  riktig-cpp report-issue
  riktig-cpp doctor [--workspace <compile_commands.json>] [--json]

The workspace is a compile_commands.json file, or the directory holding it.
Positions are 1-based, and columns count Unicode scalar values; --to is exclusive.
By default the tool prints a unified diff; --apply writes the changes, and --json prints the protocol result.
Every refactoring is experimental: it might change behavior in cases that nobody has found yet, so it runs only with --experimental.
Exit codes: 0 success, 1 refused, 2 error.
report-issue prints a draft issue for you to fill in and file; it sends nothing.
doctor checks whether the tool can work in the workspace, and changes nothing; it exits 2 when the workspace does not load.

AI agents: run `riktig-cpp skill` for instructions on using this tool.
)";

// The value of a front matter field of SKILL.md, such as "description".
std::string skillFrontMatterValue(llvm::StringRef field) {
    llvm::StringRef rest = skillText;
    std::string prefix = (field + ": ").str();
    while (!rest.empty()) {
        auto [line, remainder] = rest.split('\n');
        if (line.starts_with(prefix)) {
            return line.substr(prefix.size()).str();
        }
        rest = remainder;
    }
    return "";
}

void printInstallInstructions() {
    auto name = skillFrontMatterValue("name");
    llvm::outs() << "# Install the " << name << " skill\n"
                 << "\n"
                 << "1. Ask the user: install it for this directory only, or globally?\n"
                 << "1. Install a skill named `" << name << "`, the way you (the AI agent) do it.\n"
                 << "   Use everything below the line as its contents.\n"
                 << "\n"
                 << "---\n"
                 << "\n"
                 << "---\n"
                 << "name: " << name << "\n"
                 << "description: " << skillFrontMatterValue("description") << "\n"
                 << "---\n"
                 << "\n"
                 << "Run `" << name << " skill` and follow what it prints.\n";
}

std::optional<Position> parsePosition(llvm::StringRef text) {
    auto [line, column] = text.split(':');
    Position position;
    if (line.getAsInteger(10, position.line) || column.getAsInteger(10, position.column)) {
        return std::nullopt;
    }
    return position;
}

std::vector<std::string> splitLines(const std::string &text) {
    std::vector<std::string> lines;
    std::istringstream stream(text);
    std::string line;
    while (std::getline(stream, line)) {
        lines.push_back(line);
    }
    return lines;
}

// One hunk per file, spanning the first to the last changed line.
void printDiff(const std::string &displayPath, const std::string &before, const std::string &after) {
    auto beforeLines = splitLines(before);
    auto afterLines = splitLines(after);
    size_t prefix = 0;
    while (prefix < beforeLines.size() && prefix < afterLines.size() && beforeLines[prefix] == afterLines[prefix]) {
        ++prefix;
    }
    size_t suffix = 0;
    while (suffix < beforeLines.size() - prefix && suffix < afterLines.size() - prefix &&
           beforeLines[beforeLines.size() - 1 - suffix] == afterLines[afterLines.size() - 1 - suffix]) {
        ++suffix;
    }
    auto &out = llvm::outs();
    out << "--- a/" << displayPath << "\n+++ b/" << displayPath << "\n";
    size_t removed = beforeLines.size() - prefix - suffix;
    size_t added = afterLines.size() - prefix - suffix;
    out << "@@ -" << prefix + 1 << "," << removed << " +" << prefix + 1 << "," << added << " @@\n";
    for (size_t index = prefix; index < prefix + removed; ++index) {
        out << "-" << beforeLines[index] << "\n";
    }
    for (size_t index = prefix; index < prefix + added; ++index) {
        out << "+" << afterLines[index] << "\n";
    }
}

int report(const Workspace &workspace, const RefactoringResult &result, bool json, bool apply) {
    if (json) {
        llvm::outs() << llvm::formatv("{0:2}", toJson(result)) << "\n";
    } else if (!result.succeeded) {
        for (const auto &reason : result.reasons) {
            llvm::errs() << "Refused (" << reason.code << "): " << reason.message << "\n";
            if (reason.location) {
                llvm::errs() << "  at " << reason.location->file << ":" << reason.location->start.line << ":"
                             << reason.location->start.column << "\n";
            }
            if (!reason.suggestion.empty()) {
                llvm::errs() << "  " << reason.suggestion << "\n";
            }
        }
    }
    if (!result.succeeded) {
        return ExitRefused;
    }
    std::map<std::string, std::vector<TextEdit>> editsByFile;
    for (const auto &edit : result.edits) {
        editsByFile[edit.file].push_back(edit);
    }
    for (const auto &[file, edits] : editsByFile) {
        auto path = workspace.absolutePath(file);
        auto before = workspace.read(path);
        if (!before) {
            llvm::errs() << llvm::toString(before.takeError()) << "\n";
            return ExitError;
        }
        EditMap map;
        for (const auto &edit : edits) {
            map.add(path, Replacement{
                              .offset = edit.startOffset,
                              .length = edit.endOffset - edit.startOffset,
                              .newText = edit.newText,
                          });
        }
        auto after = map.apply(path, *before);
        if (apply) {
            std::error_code error;
            llvm::raw_fd_ostream out(path, error);
            if (error) {
                llvm::errs() << "Cannot write " << path << ": " << error.message() << "\n";
                return ExitError;
            }
            out << after;
        } else if (!json) {
            printDiff(file, *before, after);
        }
    }
    return ExitSuccess;
}

} // namespace

int run(int argc, char **argv) {
    // --experimental may come anywhere, also before the command, as a tool that wraps this one may put it.
    bool experimental = false;
    std::vector<char *> arguments;
    for (int index = 0; index < argc; ++index) {
        if (llvm::StringRef(argv[index]) == "--experimental") {
            experimental = true;
        } else {
            arguments.push_back(argv[index]);
        }
    }
    argc = static_cast<int>(arguments.size());
    argv = arguments.data();
    if (argc < 2) {
        llvm::errs() << usage;
        return ExitError;
    }
    std::string command = argv[1];
    if (command == "--help" || command == "-h") {
        llvm::outs() << usage;
        return ExitSuccess;
    }
    if (command == "install") {
        printInstallInstructions();
        return ExitSuccess;
    }
    if (command == "skill") {
        llvm::outs() << skillText;
        return ExitSuccess;
    }
    if (command == "report-issue") {
        llvm::outs() << draftIssue(currentEnvironment());
        return ExitSuccess;
    }
    std::map<std::string, std::string> options;
    bool apply = false;
    bool json = false;
    for (int index = 2; index < argc; ++index) {
        std::string argument = argv[index];
        if (argument == "--apply") {
            apply = true;
        } else if (argument == "--json") {
            json = true;
        } else if (argument.starts_with("--") && index + 1 < argc) {
            options[argument.substr(2)] = argv[++index];
        } else {
            llvm::errs() << "Unexpected argument " << argument << "\n" << usage;
            return ExitError;
        }
    }
    if (command == "doctor") {
        std::optional<std::string> workspacePath;
        if (options.contains("workspace")) {
            workspacePath = options["workspace"];
        }
        auto report = checkDoctor(workspacePath, currentDoctorEnvironment());
        if (json) {
            llvm::outs() << llvm::formatv("{0:2}", report.toJson()) << "\n";
        } else {
            llvm::outs() << report.render();
        }
        return report.workspaceFailed() ? ExitError : ExitSuccess;
    }
    auto workspace = Workspace::load(options["workspace"]);
    if (!workspace) {
        llvm::errs() << llvm::toString(workspace.takeError()) << "\n";
        return ExitError;
    }
    auto file = workspace->absolutePath(options["file"]);
    if (!llvm::sys::fs::exists(file)) {
        llvm::errs() << "No such file: " << options["file"] << "\n";
        return ExitError;
    }
    if (isExperimentalRefactoring(command) && !experimental) {
        return report(*workspace,
                      RefactoringResult::refused(
                          workspace->root(),
                          makeRefusal(refusal_codes::ExperimentalRefactoring,
                                      command + " is experimental: it might change behavior in cases that nobody has "
                                                "found yet.",
                                      std::nullopt, "Pass --experimental to run it anyway, and check its result.")),
                      json, apply);
    }
    if (command == "rename") {
        auto at = parsePosition(options["at"]);
        if (!at || options["new-name"].empty()) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace,
                      rename(*workspace, RenameRequest{.file = file, .at = *at, .newName = options["new-name"]}), json,
                      apply);
    }
    if (command == "extract-iife") {
        auto from = parsePosition(options["from"]);
        auto to = parsePosition(options["to"]);
        if (!from || !to) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace, extractIife(*workspace, ExtractIifeRequest{.file = file, .from = *from, .to = *to}),
                      json, apply);
    }
    if (command == "extract-method") {
        auto from = parsePosition(options["from"]);
        auto to = parsePosition(options["to"]);
        if (!from || !to || options["new-name"].empty()) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace,
                      extractMethod(*workspace,
                                    ExtractMethodRequest{
                                        .file = file,
                                        .from = *from,
                                        .to = *to,
                                        .newName = options["new-name"],
                                    }),
                      json, apply);
    }
    if (command == "make-method-static") {
        auto at = parsePosition(options["at"]);
        if (!at) {
            llvm::errs() << usage;
            return ExitError;
        }
        MakeMethodStaticRequest request{.file = file, .at = *at};
        if (options.contains("receiver-name")) {
            request.receiverName = options["receiver-name"];
        }
        if (options.contains("pass")) {
            request.pass = options["pass"];
        }
        return report(*workspace, makeMethodStatic(*workspace, request), json, apply);
    }
    if (command == "move-static-member") {
        auto at = parsePosition(options["at"]);
        if (!at || options["target"].empty()) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(
            *workspace,
            moveStaticMember(*workspace, MoveStaticMemberRequest{.file = file, .at = *at, .target = options["target"]}),
            json, apply);
    }
    if (command == "convert-to-instance-method") {
        auto at = parsePosition(options["at"]);
        if (!at || options["receiver"].empty()) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(
            *workspace,
            convertToInstanceMethod(
                *workspace, ConvertToInstanceMethodRequest{.file = file, .at = *at, .receiver = options["receiver"]}),
            json, apply);
    }
    if (command == "extract-object-from-arguments") {
        auto at = parsePosition(options["at"]);
        if (!at || options["parameters"].empty() || options["type-name"].empty()) {
            llvm::errs() << usage;
            return ExitError;
        }
        ExtractObjectFromArgumentsRequest request{
            .file = file,
            .at = *at,
            .parameters = {},
            .typeName = options["type-name"],
            .parameterName = options["parameter-name"],
        };
        llvm::SmallVector<llvm::StringRef> names;
        llvm::StringRef(options["parameters"]).split(names, ',');
        for (auto name : names) {
            request.parameters.push_back(name.trim().str());
        }
        return report(*workspace, extractObjectFromArguments(*workspace, request), json, apply);
    }
    if (command == "return-from-each-branch") {
        auto at = parsePosition(options["at"]);
        if (!at) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace,
                      returnFromEachBranch(*workspace, ReturnFromEachBranchRequest{.file = file, .at = *at}), json,
                      apply);
    }
    if (command == "extract-variable") {
        auto from = parsePosition(options["from"]);
        auto to = parsePosition(options["to"]);
        if (!from || !to || options["new-name"].empty()) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace,
                      extractVariable(*workspace,
                                      ExtractVariableRequest{
                                          .file = file,
                                          .from = *from,
                                          .to = *to,
                                          .newName = options["new-name"],
                                      }),
                      json, apply);
    }
    if (command == "extract-constant") {
        auto from = parsePosition(options["from"]);
        auto to = parsePosition(options["to"]);
        if (!from || !to || options["name"].empty()) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(
            *workspace,
            extractConstant(*workspace,
                            ExtractConstantRequest{.file = file, .from = *from, .to = *to, .name = options["name"]}),
            json, apply);
    }
    if (command == "replace-parameter-with-value") {
        auto at = parsePosition(options["at"]);
        if (!at) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace,
                      replaceParameterWithValue(*workspace, ReplaceParameterWithValueRequest{.file = file, .at = *at}),
                      json, apply);
    }
    if (command == "inline-function") {
        auto at = parsePosition(options["at"]);
        if (!at) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace, inlineFunction(*workspace, InlineFunctionRequest{.file = file, .at = *at}), json,
                      apply);
    }
    if (command == "replace-duplicate-method") {
        auto at = parsePosition(options["at"]);
        auto duplicateAt = parsePosition(options["duplicate-at"]);
        if (!at || !duplicateAt) {
            llvm::errs() << usage;
            return ExitError;
        }
        auto duplicateFile =
            options.contains("duplicate-file") ? workspace->absolutePath(options["duplicate-file"]) : file;
        return report(*workspace,
                      replaceDuplicateMethod(*workspace,
                                             ReplaceDuplicateMethodRequest{
                                                 .file = file,
                                                 .at = *at,
                                                 .duplicateFile = duplicateFile,
                                                 .duplicateAt = *duplicateAt,
                                             }),
                      json, apply);
    }
    if (command == "unroll-loop") {
        auto at = parsePosition(options["at"]);
        if (!at) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace, unrollLoop(*workspace, UnrollLoopRequest{.file = file, .at = *at}), json, apply);
    }
    if (command == "remove-dead-assignment") {
        auto at = parsePosition(options["at"]);
        if (!at) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace,
                      removeDeadAssignment(*workspace, RemoveDeadAssignmentRequest{.file = file, .at = *at}), json,
                      apply);
    }
    if (command == "inline-variable") {
        auto at = parsePosition(options["at"]);
        if (!at) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace, inlineVariable(*workspace, InlineVariableRequest{.file = file, .at = *at}), json,
                      apply);
    }
    if (command == "remove-unused-include") {
        auto at = parsePosition(options["at"]);
        if (!at) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace, removeUnusedInclude(*workspace, RemoveUnusedIncludeRequest{.file = file, .at = *at}),
                      json, apply);
    }
    if (command == "introduce-guard-clause") {
        auto at = parsePosition(options["at"]);
        if (!at) {
            llvm::errs() << usage;
            return ExitError;
        }
        return report(*workspace,
                      introduceGuardClause(*workspace, IntroduceGuardClauseRequest{.file = file, .at = *at}), json,
                      apply);
    }
    llvm::errs() << "Unknown command " << command << "\n" << usage;
    return ExitError;
}

int main(int argc, char **argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception &exception) {
        llvm::errs() << "Unexpected error: " << exception.what() << "\n";
    } catch (...) {
        llvm::errs() << "Unexpected error\n";
    }
    llvm::errs() << crashMessage(currentEnvironment().toolVersion);
    return ExitError;
}
