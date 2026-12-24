#include "Doctor.h"
#include "Explanations.h"
#include "McpServer.h"
#include "Refactorings.h"
#include "ReportIssue.h"
#include "Results.h"
#include "SkillText.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/raw_ostream.h"

#include <exception>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace riktig;

namespace {

constexpr int ExitSuccess = 0;
constexpr int ExitRefused = 1;
constexpr int ExitError = 2;

const char *usage = R"(Usage:
  riktig-cpp rename --workspace <compile_commands.json> --file <file> --at <line>:<column> --new-name <name> --experimental [--apply] [--json]
  riktig-cpp extract-iife --workspace <compile_commands.json> --file <file> --range <line>:<column>-<line>:<column> --experimental [--apply] [--json]
  riktig-cpp extract-method --workspace <compile_commands.json> --file <file> --range <line>:<column>-<line>:<column> --new-name <name> --experimental [--apply] [--json]
  riktig-cpp make-method-static --workspace <compile_commands.json> --file <file> --at <line>:<column> [--receiver-name <name>] --experimental [--apply] [--json]
  riktig-cpp move-static-member --workspace <compile_commands.json> --file <file> --at <line>:<column> --target <qualified name> --experimental [--apply] [--json]
  riktig-cpp convert-to-instance-method --workspace <compile_commands.json> --file <file> --at <line>:<column> --receiver <parameter> --experimental [--apply] [--json]
  riktig-cpp extract-object-from-arguments --workspace <compile_commands.json> --file <file> --at <line>:<column> --parameters <name>,<name>... --type-name <name> [--parameter-name <name>] --experimental [--apply] [--json]
  riktig-cpp return-from-each-branch --workspace <compile_commands.json> --file <file> --at <line>:<column> --experimental [--apply] [--json]
  riktig-cpp extract-variable --workspace <compile_commands.json> --file <file> --range <line>:<column>-<line>:<column> --new-name <name> --experimental [--apply] [--json]
  riktig-cpp extract-constant --workspace <compile_commands.json> --file <file> --range <line>:<column>-<line>:<column> --new-name <name> --experimental [--apply] [--json]
  riktig-cpp replace-parameter-with-value --workspace <compile_commands.json> --file <file> --at <line>:<column> --experimental [--apply] [--json]
  riktig-cpp inline-function --workspace <compile_commands.json> --file <file> --at <line>:<column> --experimental [--apply] [--json]
  riktig-cpp replace-duplicate-method --workspace <compile_commands.json> --file <file> --at <line>:<column> [--keep-file <file>] --keep-at <line>:<column> [--keep-selection-pattern <regex>] --experimental [--apply] [--json]
  riktig-cpp remove-dead-assignment --workspace <compile_commands.json> --file <file> --at <line>:<column> --experimental [--apply] [--json]
  riktig-cpp inline-variable --workspace <compile_commands.json> --file <file> --at <line>:<column> --experimental [--apply] [--json]
  riktig-cpp remove-unused-include --workspace <compile_commands.json> --file <file> --at <line>:<column> --experimental [--apply] [--json]
  riktig-cpp introduce-guard-clause --workspace <compile_commands.json> --file <file> --at <line>:<column> --experimental [--apply] [--json]
  riktig-cpp unroll-loop --workspace <compile_commands.json> --file <file> --at <line>:<column> --experimental [--apply] [--json]
  riktig-cpp explain-refusal <code> [--json]
  riktig-cpp mcp
  riktig-cpp skill
  riktig-cpp install
  riktig-cpp report-issue
  riktig-cpp doctor [--workspace <compile_commands.json>] [--json]

The workspace is a compile_commands.json file, or the directory holding it.
Positions are 1-based, and columns count Unicode scalar values; a range ends just after its last character.
--selection-pattern <regex> checks the location, or with one capturing group and no position, gives it.
Every refactoring is experimental, and is refused without --experimental.
replace-duplicate-method deletes the function at --at, and calls the one at --keep-at instead.
By default the tool prints a unified diff; --apply writes the changes, and --json prints the protocol result.
Exit codes: 0 success, 1 refused, 2 error.
--allow-caller-info-changes is taken by every refactoring but rename; a change of caller information is still refused.
explain-refusal says what a refusal or warning code means, and what to do about it.
mcp runs a Model Context Protocol server on stdin and stdout.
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

std::string describeLocation(const std::optional<FileRange> &location) {
    return location ? "  at " + location->file + ":" + std::to_string(location->start.line) + ":" +
                          std::to_string(location->start.column) + "\n"
                    : "";
}

void printResult(const RefactoringResult &result, bool json) {
    if (json) {
        llvm::outs() << llvm::formatv("{0:2}", toJson(result)) << "\n";
    } else if (!result.succeeded) {
        for (const auto &reason : result.reasons) {
            llvm::errs() << "Refused (" << reason.code << "): " << reason.message << "\n";
            llvm::errs() << describeLocation(reason.location);
            if (!reason.suggestion.empty()) {
                llvm::errs() << "  " << reason.suggestion << "\n";
            }
        }
    }
    if (!json) {
        for (const auto &warning : result.warnings) {
            llvm::errs() << "Warning (" << warning.code << "): " << warning.message << "\n"
                         << describeLocation(warning.location);
        }
    }
}

// What follows the command: options with values, switches, and other arguments.
struct Arguments {
    std::map<std::string, std::string> values;
    std::set<std::string> switches;
    std::vector<std::string> positional;
};

int usageError(const llvm::Twine &message) {
    llvm::errs() << message << "\n" << usage;
    return ExitError;
}

// Reads the arguments of a command that takes these, or says which one it does not take.
std::optional<std::string> readArguments(llvm::ArrayRef<std::string> given, const std::set<std::string> &valueOptions,
                                         const std::set<std::string> &switches, size_t positionalCount,
                                         Arguments &arguments) {
    for (size_t index = 0; index < given.size(); ++index) {
        llvm::StringRef argument = given[index];
        llvm::StringRef name = argument;
        bool isOption = name.consume_front("--");
        if (isOption && switches.contains(name.str())) {
            arguments.switches.insert(name.str());
        } else if (isOption && valueOptions.contains(name.str())) {
            if (index + 1 == given.size()) {
                return ("The option " + argument + " needs a value").str();
            }
            arguments.values[name.str()] = given[++index];
        } else if (argument.starts_with("-")) {
            return ("Unknown option " + argument).str();
        } else if (arguments.positional.size() == positionalCount) {
            return ("Unexpected argument " + argument).str();
        } else {
            arguments.positional.push_back(argument.str());
        }
    }
    return std::nullopt;
}

llvm::json::Object positionJson(const Position &position) {
    return llvm::json::Object{{.K = "line", .V = position.line}, {.K = "column", .V = position.column}};
}

// The location that the options with these names give, or nothing when none of them is given.
std::optional<llvm::json::Object> locationJson(const Arguments &arguments, const std::string &file,
                                               const std::string &at, const std::string &pattern) {
    llvm::json::Object location;
    auto given = [&](const std::string &name) -> const std::string * {
        auto found = arguments.values.find(name);
        return found == arguments.values.end() ? nullptr : &found->second;
    };
    if (const auto *value = given(file)) {
        location["file"] = *value;
    }
    if (const auto *value = given(at)) {
        auto position = parsePosition(*value);
        location["start"] = positionJson(position.value_or(Position{.line = 0, .column = 0}));
    }
    if (const auto *value = given(pattern)) {
        location["selectionPattern"] = *value;
    }
    return location.empty() ? std::nullopt : std::optional(std::move(location));
}

// The request that the command line asks for, or what is wrong with the command line.
std::optional<std::string> readRequest(const Refactoring &refactoring, const Arguments &arguments, Request &request) {
    auto values = arguments.values;
    request.refactoring = refactoring.name;
    request.workspace = values["workspace"];
    auto position = [&](llvm::StringRef name, llvm::StringRef text,
                        std::optional<Position> &parsed) -> std::optional<std::string> {
        parsed = parsePosition(text);
        if (!parsed) {
            return ("--" + name + " takes LINE:COLUMN, not " + text).str();
        }
        return std::nullopt;
    };
    for (const auto &[name, value] : values) {
        std::optional<Position> parsed;
        if (name == "at" || name == "from" || name == "to" || name == "keep-at" || name == "duplicate-at") {
            if (auto problem = position(name, value, parsed)) {
                return problem;
            }
        }
    }
    request.location.file = values["file"];
    if (values.contains("selection-pattern")) {
        request.location.selectionPattern = values["selection-pattern"];
    }
    if (values.contains("at")) {
        request.location.start = parsePosition(values["at"]);
    }
    if (values.contains("range")) {
        if (values.contains("from") || values.contains("to")) {
            return "Give --range or --from and --to, not both";
        }
        auto [from, to] = llvm::StringRef(values["range"]).split('-');
        if (auto problem = position("range", from, request.location.start)) {
            return problem;
        }
        if (auto problem = position("range", to, request.location.end)) {
            return problem;
        }
    }
    if (values.contains("from")) {
        request.location.start = parsePosition(values["from"]);
    }
    if (values.contains("to")) {
        request.location.end = parsePosition(values["to"]);
    }
    if (arguments.switches.contains("experimental")) {
        request.options["experimental"] = true;
    }
    if (arguments.switches.contains("allow-caller-info-changes")) {
        request.options["allowCallerInfoChanges"] = true;
    }
    for (const auto &option : refactoring.options) {
        if (option.type == OptionType::Location) {
            if (auto location = locationJson(arguments, option.flag + "-file", option.flag + "-at",
                                             option.flag + "-selection-pattern")) {
                request.options[option.name] = std::move(*location);
            }
        } else if (values.contains(option.flag) && option.type == OptionType::Names) {
            llvm::SmallVector<llvm::StringRef> names;
            llvm::StringRef(values[option.flag]).split(names, ',');
            llvm::json::Array array;
            for (auto name : names) {
                array.push_back(name.trim().str());
            }
            request.options[option.name] = std::move(array);
        } else if (values.contains(option.flag)) {
            request.options[option.name] = values[option.flag];
        }
    }
    // The form before `--keep-at`: `--at` is the function to keep.
    if (values.contains("duplicate-at") || values.contains("duplicate-file")) {
        if (request.options.get("keep")) {
            return "--duplicate-at does not go with --keep-at";
        }
        if (auto keep = locationJson(arguments, "file", "at", "selection-pattern")) {
            request.options["keep"] = std::move(*keep);
        }
        request.location = RequestedLocation{
            .file = values.contains("duplicate-file") ? values["duplicate-file"] : values["file"],
            .start = std::nullopt,
            .end = std::nullopt,
            .selectionPattern = std::nullopt,
        };
        if (values.contains("duplicate-at")) {
            request.location.start = parsePosition(values["duplicate-at"]);
        }
    }
    return std::nullopt;
}

int refactor(const Refactoring &refactoring, llvm::ArrayRef<std::string> given) {
    std::set<std::string> valueOptions{"workspace", "file", "selection-pattern"};
    if (refactoring.location == LocationKind::Cursor) {
        valueOptions.insert("at");
    } else {
        valueOptions.insert({"from", "to", "range"});
    }
    for (const auto &option : refactoring.options) {
        if (option.type == OptionType::Location) {
            valueOptions.insert({option.flag + "-file", option.flag + "-at", option.flag + "-selection-pattern"});
        } else {
            valueOptions.insert(option.flag);
        }
    }
    if (refactoring.name == "replace-duplicate-method") {
        valueOptions.insert({"duplicate-file", "duplicate-at"});
    }
    Arguments arguments;
    std::set<std::string> switches{"apply", "json", "experimental"};
    if (takesCallerInfoOption(refactoring)) {
        switches.insert("allow-caller-info-changes");
    }
    if (auto problem = readArguments(given, valueOptions, switches, 0, arguments)) {
        return usageError(*problem + " for " + refactoring.name);
    }
    Request request;
    if (auto problem = readRequest(refactoring, arguments, request)) {
        return usageError(*problem);
    }
    bool apply = arguments.switches.contains("apply");
    bool json = arguments.switches.contains("json");
    auto outcome = runRequest(request);
    if (!outcome) {
        llvm::errs() << llvm::toString(outcome.takeError()) << "\nRun `riktig-cpp --help` for usage.\n";
        return ExitError;
    }
    RefactoringResult &result = outcome->result;
    for (auto &reason : result.reasons) {
        if (reason.code == experimentalRefusal().code) {
            reason.suggestion = "Pass `--experimental` to run it anyway.";
        }
    }
    if (!result.succeeded) {
        printResult(result, json);
        return ExitRefused;
    }
    auto files = editedFiles(*outcome->workspace, result.edits);
    if (!files) {
        llvm::errs() << llvm::toString(files.takeError()) << "\n";
        return ExitError;
    }
    if (apply) {
        if (auto error = writeFiles(*outcome->workspace, *files)) {
            llvm::errs() << llvm::toString(std::move(error)) << "\n";
            return ExitError;
        }
    }
    printResult(result, json);
    if (!apply && !json) {
        for (const auto &file : *files) {
            printDiff(file.displayPath, file.before, file.after);
        }
    }
    return ExitSuccess;
}

int doctor(llvm::ArrayRef<std::string> given) {
    Arguments arguments;
    if (auto problem = readArguments(given, {"workspace"}, {"json"}, 0, arguments)) {
        return usageError(*problem + " for doctor");
    }
    std::optional<std::string> workspacePath;
    if (arguments.values.contains("workspace")) {
        workspacePath = arguments.values["workspace"];
    }
    auto report = checkDoctor(workspacePath, currentDoctorEnvironment());
    if (arguments.switches.contains("json")) {
        llvm::outs() << llvm::formatv("{0:2}", report.toJson()) << "\n";
    } else {
        llvm::outs() << report.render();
    }
    return report.workspaceFailed() ? ExitError : ExitSuccess;
}

int explainRefusal(llvm::ArrayRef<std::string> given) {
    Arguments arguments;
    if (auto problem = readArguments(given, {}, {"json"}, 1, arguments)) {
        return usageError(*problem + " for explain-refusal");
    }
    if (arguments.positional.empty()) {
        return usageError("explain-refusal needs a code");
    }
    auto explanation = explainCode(arguments.positional.front());
    if (!explanation) {
        llvm::errs() << unknownCodeMessage(arguments.positional.front()) << "\n";
        return ExitError;
    }
    if (arguments.switches.contains("json")) {
        llvm::outs() << llvm::formatv("{0:2}", explanation->toJson()) << "\n";
    } else {
        llvm::outs() << explanation->render();
    }
    return ExitSuccess;
}

} // namespace

int run(int argc, char **argv) {
    if (argc < 2) {
        llvm::errs() << usage;
        return ExitError;
    }
    std::string command = argv[1];
    std::vector<std::string> given(argv + 2, argv + argc);
    if (command == "--help" || command == "-h") {
        llvm::outs() << usage;
        return ExitSuccess;
    }
    if (const auto *refactoring = findRefactoring(command)) {
        return refactor(*refactoring, given);
    }
    if (command == "doctor") {
        return doctor(given);
    }
    if (command == "explain-refusal") {
        return explainRefusal(given);
    }
    if (command != "install" && command != "skill" && command != "report-issue" && command != "mcp") {
        return usageError("Unknown command " + command);
    }
    Arguments arguments;
    if (auto problem = readArguments(given, {}, {}, 0, arguments)) {
        return usageError(*problem + " for " + command);
    }
    if (command == "install") {
        printInstallInstructions();
    } else if (command == "skill") {
        llvm::outs() << skillText;
    } else if (command == "report-issue") {
        llvm::outs() << draftIssue(currentEnvironment());
    } else {
        serveMcp(currentEnvironment().toolVersion);
    }
    return ExitSuccess;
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
