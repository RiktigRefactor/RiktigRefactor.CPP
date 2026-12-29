// The command line and the MCP server, run as processes, and writing files through the library.
#include "Refactorings.h"

#include "llvm/ADT/SmallString.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

using namespace riktig;
using llvm::json::Array;
using llvm::json::Object;
using llvm::json::Value;

namespace {

int failures = 0;
std::string tool;

void check(bool holds, const llvm::Twine &message) {
    if (!holds) {
        llvm::errs() << "FAILED: " << message << "\n";
        ++failures;
    }
}

std::string join(llvm::StringRef directory, llvm::StringRef name) {
    llvm::SmallString<256> path(directory);
    llvm::sys::path::append(path, name);
    return std::string(path);
}

void write(llvm::StringRef path, llvm::StringRef text) {
    std::error_code error;
    llvm::raw_fd_ostream out(path, error);
    out << text;
}

std::string read(llvm::StringRef path) {
    auto buffer = llvm::MemoryBuffer::getFile(path);
    return buffer ? (*buffer)->getBuffer().str() : std::string();
}

const char *const Program = "int twice(int value) { return value * 2; }\n\nint main() { return twice(0); }\n";
const char *const Renamed = "int doubled(int value) { return value * 2; }\n\nint main() { return doubled(0); }\n";

// A directory with `root`, holding a one-file workspace, and `outside` beside it.
struct TestWorkspace {
    std::string directory;
    std::string root;
    std::string outside;
    std::string main;

    TestWorkspace() {
        llvm::SmallString<256> unique;
        llvm::sys::fs::createUniqueDirectory("riktig-interface", unique);
        llvm::SmallString<256> real;
        llvm::sys::fs::real_path(unique, real);
        directory = std::string(real);
        root = join(directory, "root");
        outside = join(directory, "outside");
        llvm::sys::fs::create_directory(root);
        llvm::sys::fs::create_directory(outside);
        main = join(root, "main.cpp");
        write(main, Program);
        Value commands = Array{Object{{.K = "directory", .V = root},
                                      {.K = "file", .V = "main.cpp"},
                                      {.K = "command", .V = "clang++ -std=c++20 -c main.cpp"}}};
        write(join(root, "compile_commands.json"), llvm::formatv("{0}", commands).str());
    }
    ~TestWorkspace() { llvm::sys::fs::remove_directories(directory); }
};

struct Run {
    int exitCode;
    std::string output;
    std::string errors;
};

Run run(const TestWorkspace &workspace, const std::vector<std::string> &arguments, llvm::StringRef input = "") {
    std::string inputPath = join(workspace.directory, "stdin");
    std::string outputPath = join(workspace.directory, "stdout");
    std::string errorPath = join(workspace.directory, "stderr");
    write(inputPath, input);
    // A redirect writes over an existing file without truncating it.
    llvm::sys::fs::remove(outputPath);
    llvm::sys::fs::remove(errorPath);
    std::vector<llvm::StringRef> argv{tool};
    argv.insert(argv.end(), arguments.begin(), arguments.end());
    std::optional<llvm::StringRef> redirects[] = {llvm::StringRef(inputPath), llvm::StringRef(outputPath),
                                                  llvm::StringRef(errorPath)};
    int exitCode = llvm::sys::ExecuteAndWait(tool, argv, std::nullopt, redirects, /*SecondsToWait=*/300);
    return {.exitCode = exitCode, .output = read(outputPath), .errors = read(errorPath)};
}

// Sends the lines to one server, and returns its responses; anything on stdout that is not a message fails.
std::vector<Object> serve(const TestWorkspace &workspace, const std::vector<std::string> &lines) {
    std::string input;
    for (const auto &line : lines) {
        input += line + "\n";
    }
    auto result = run(workspace, {"mcp"}, input);
    check(result.exitCode == 0,
          "the server exits 0 when its input ends, not " + llvm::Twine(result.exitCode) + ": " + result.errors);
    std::vector<Object> responses;
    llvm::StringRef rest = result.output;
    while (!rest.empty()) {
        auto [line, remainder] = rest.split('\n');
        rest = remainder;
        auto message = llvm::json::parse(line.rtrim());
        if (!message) {
            llvm::consumeError(message.takeError());
            check(false, "not a protocol message on stdout: " + line);
        } else if (auto *object = message->getAsObject()) {
            check(object->getString("jsonrpc") == "2.0", "a message has jsonrpc 2.0: " + line);
            responses.push_back(std::move(*object));
        }
    }
    return responses;
}

std::string current(llvm::StringRef method, Object params, int id) {
    params["_meta"] = Object{{.K = "io.modelcontextprotocol/protocolVersion", .V = "2026-07-28"},
                             {.K = "io.modelcontextprotocol/clientCapabilities", .V = Object{}}};
    Value message = Object{{.K = "jsonrpc", .V = "2.0"},
                           {.K = "id", .V = id},
                           {.K = "method", .V = method},
                           {.K = "params", .V = std::move(params)}};
    return llvm::formatv("{0}", message).str();
}

std::string call(llvm::StringRef name, Object arguments, int id = 1) {
    return current("tools/call", Object{{.K = "name", .V = name}, {.K = "arguments", .V = std::move(arguments)}}, id);
}

Object renameArguments(const TestWorkspace &workspace, bool apply, bool experimental = true,
                       llvm::StringRef file = "main.cpp", llvm::StringRef pattern = "int (twice)\\(") {
    Object options{{.K = "newName", .V = "doubled"}};
    if (experimental) {
        options["experimental"] = true;
    }
    return Object{
        {.K = "workspace", .V = workspace.root},
        {.K = "location", .V = Object{{.K = "file", .V = file}, {.K = "selectionPattern", .V = pattern}}},
        {.K = "options", .V = std::move(options)},
        {.K = "apply", .V = apply},
    };
}

std::string text(const Object &result) {
    const auto *content = result.getArray("content");
    return content && !content->empty() ? (*content)[0].getAsObject()->getString("text").value_or("").str() : "";
}

// The result of one tool call.
Object callOnce(const TestWorkspace &workspace, llvm::StringRef name, Object arguments) {
    auto responses = serve(workspace, {call(name, std::move(arguments))});
    check(responses.size() == 1 && responses[0].getObject("result"), "a result of " + name);
    return responses.size() == 1 && responses[0].getObject("result") ? *responses[0].getObject("result") : Object{};
}

std::string refusalCode(const Object &result) {
    const auto *structured = result.getObject("structuredContent");
    const auto *reasons = structured ? structured->getArray("reasons") : nullptr;
    return reasons ? (*reasons)[0].getAsObject()->getString("code").value_or("").str() : "";
}

void testProtocol() {
    TestWorkspace workspace;
    auto responses = serve(
        workspace,
        {
            R"({"jsonrpc":"2.0","id":0,"method":"tools/list"})",
            R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25","capabilities":{},"clientInfo":{"name":"t","version":"1"}}})",
            R"({"jsonrpc":"2.0","method":"notifications/initialized"})",
            R"({"jsonrpc":"2.0","id":2,"method":"tools/list"})",
            "this is not JSON",
            "[1]",
            R"({"jsonrpc":"2.0","id":3,"method":"resources/list"})",
            current("server/discover", Object{}, 4),
            current("tools/list", Object{}, 5),
            call("no_such_tool", Object{}, 6),
            call("list_refactorings", Object{}, 7),
        });
    check(responses.size() == 10, "one response for each request, not " + llvm::Twine(responses.size()));
    if (responses.size() != 10) {
        return;
    }
    auto errorCode = [&](size_t index) {
        const auto *error = responses[index].getObject("error");
        return error ? error->getInteger("code").value_or(0) : 0;
    };
    check(errorCode(0) == -32602, "a request before initialize is an error");
    check(responses[1].getObject("result")->getString("protocolVersion") == "2025-11-25", "initialize");
    const auto *tools = responses[2].getObject("result")->getArray("tools");
    check(tools->size() == allRefactorings().size() + 2, "a tool for each refactoring, and two more");
    bool hasRename = false;
    for (const auto &entry : *tools) {
        const auto *tool = entry.getAsObject();
        const auto *schema = tool->getObject("inputSchema");
        check(schema->getBoolean("additionalProperties") == false, "a schema forbids other properties");
        if (tool->getString("name") == "rename") {
            hasRename = true;
            check(tool->getString("description")->starts_with("Experimental, needs options.experimental: true."),
                  "the description says that the tool is experimental");
            check(schema->getObject("properties")
                      ->getObject("location")
                      ->getObject("properties")
                      ->getObject("selectionPattern")
                      ->getString("description")
                      ->starts_with("It is important to specify accurately"),
                  "selectionPattern is explained");
        }
    }
    check(hasRename, "there is a rename tool");
    check(errorCode(3) == -32700, "text that is not JSON is a parse error");
    check(errorCode(4) == -32600, "an array is not a request");
    check(errorCode(5) == -32601, "there are no resources");
    check(responses[6].getObject("result")->getArray("supportedVersions") != nullptr, "server/discover");
    check(responses[7].getObject("result")->getString("resultType") == "complete", "tools/list, current version");
    check(errorCode(8) == -32602, "an unknown tool is invalid parameters");
    const auto *refactorings =
        responses[9].getObject("result")->getObject("structuredContent")->getArray("refactorings");
    check((*refactorings)[1].getAsObject()->getString("name") == "extract_iife", "refactorings are named as tools");
}

void testToolCalls() {
    TestWorkspace workspace;
    auto preview = callOnce(workspace, "rename", renameArguments(workspace, false));
    check(preview.getBoolean("isError") == false, "a preview succeeds: " + text(preview));
    check(preview.getObject("structuredContent")->getArray("edits")->size() == 2, "a preview has the edits");
    const auto *commit = preview.getObject("structuredContent")->getObject("commit");
    check(commit && commit->getString("subject") == ". r Rename `twice` -> `doubled`", "and a commit message");
    check(read(workspace.main) == Program, "a preview writes nothing");

    auto gated = callOnce(workspace, "rename", renameArguments(workspace, true, false));
    check(gated.getBoolean("isError") == true && refusalCode(gated) == "experimental-refactoring",
          "without experimental the call is refused");
    check(read(workspace.main) == Program, "a refused call writes nothing");

    auto mismatch = callOnce(workspace, "rename", renameArguments(workspace, true, true, "main.cpp", "int (value)\\("));
    check(refusalCode(mismatch) == "pattern-not-found", "a pattern that matches nothing is refused");

    write(join(workspace.outside, "other.cpp"), Program);
    auto outside = callOnce(workspace, "rename", renameArguments(workspace, true, true, "../outside/other.cpp"));
    check(outside.getBoolean("isError") == true && !outside.getObject("structuredContent") &&
              llvm::StringRef(text(outside)).contains("outside the workspace"),
          "a file outside the workspace is a mistake in the request: " + text(outside));
    check(read(join(workspace.outside, "other.cpp")) == Program, "and is not written");

    Object misspelled = renameArguments(workspace, true);
    misspelled.getObject("options")->try_emplace("newNmae", "x");
    auto wrong = callOnce(workspace, "rename", std::move(misspelled));
    check(wrong.getBoolean("isError") == true && llvm::StringRef(text(wrong)).contains("newNmae"),
          "a misspelled option is an error");

    auto explained = callOnce(workspace, "explain_refusal", Object{{.K = "code", .V = "macro-involved"}});
    check(explained.getObject("structuredContent")->getArray("nextSteps") != nullptr, "explain_refusal");
    auto unknown = callOnce(workspace, "explain_refusal", Object{{.K = "code", .V = "no-such-code"}});
    check(unknown.getBoolean("isError") == true && llvm::StringRef(text(unknown)).contains("macro-involved"),
          "an unknown code gets the codes that there are");

    auto applied = callOnce(workspace, "rename", renameArguments(workspace, true));
    check(applied.getBoolean("isError") == false, "apply succeeds: " + text(applied));
    check(read(workspace.main) == Renamed, "apply writes the files");
}

void testDeeplyNestedMessage() {
    TestWorkspace workspace;
    constexpr int Depth = 200000;
    std::string nested = std::string(Depth, '[') + std::string(Depth, ']');
    auto responses =
        serve(workspace, {nested, R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"a":)" + nested + "}}",
                          R"({"jsonrpc":"2.0","id":2,"method":"ping","params":{"a":"[[]]\\"}})"});
    check(responses.size() == 3, "the server answers each message, and does not crash");
    if (responses.size() == 3) {
        check(responses[0].getObject("error") && responses[1].getObject("error"), "a nested message is an error");
        check(responses[2].getInteger("id") == 2, "the server goes on");
    }
}

void testCommandLine() {
    TestWorkspace workspace;
    std::vector<std::string> rename{"rename",   "--workspace", workspace.root, "--file",
                                    "main.cpp", "--new-name",  "doubled",      "--experimental"};
    auto with = [&](std::vector<std::string> more) {
        auto arguments = rename;
        arguments.insert(arguments.end(), more.begin(), more.end());
        return run(workspace, arguments);
    };
    auto unknownOption = with({"--at", "1:5", "--aply"});
    check(unknownOption.exitCode == 2 && llvm::StringRef(unknownOption.errors).contains("Unknown option --aply"),
          "an unknown option is a usage error: " + unknownOption.errors);
    check(!llvm::StringRef(unknownOption.errors).contains("This is a bug"), "and not a bug");
    check(!llvm::StringRef(unknownOption.errors).contains("Usage:") &&
              llvm::StringRef(unknownOption.errors).contains("riktig-cpp --help"),
          "a mistake gets a hint to --help, not the whole usage: " + unknownOption.errors);
    check(run(workspace, {"skill", "--verbose"}).exitCode == 2, "an unknown option of skill");
    check(with({"--range", "1:5-1:10"}).exitCode == 2, "a cursor refactoring takes no range");

    auto byPattern = with({"--selection-pattern", "int (twice)\\("});
    check(byPattern.exitCode == 0 && llvm::StringRef(byPattern.output).contains("+int doubled"),
          "a pattern gives the location: " + byPattern.errors);
    check(with({"--at", "1:5", "--selection-pattern", "twice"}).exitCode == 0, "a pattern that matches");
    auto mismatch = with({"--at", "1:15", "--selection-pattern", "twice"});
    check(mismatch.exitCode == 1 && llvm::StringRef(mismatch.errors).contains("selection-pattern-mismatch"),
          "a pattern that does not match: " + mismatch.errors);
    check(with({"--at", "1:10", "--selection-pattern", "twice"}).exitCode == 1, "a cursor just after a name");
    auto ambiguous = with({"--selection-pattern", "(twice)"});
    check(ambiguous.exitCode == 1 && llvm::StringRef(ambiguous.errors).contains("pattern-ambiguous"),
          "a pattern that matches twice: " + ambiguous.errors);
    check(with({"--at", "9:1"}).exitCode == 2, "a position outside the file is a mistake in the request");
    check(with({"--at", "1:5", "--allow-caller-info-changes"}).exitCode == 2, "rename takes no caller information");
    check(read(workspace.main) == Program, "nothing was written");

    // Every line break, also a lone carriage return, is `\n` to a pattern.
    write(workspace.main, "int twice(int value);\rint twice(int value) { return value * 2; }\r\nint main() {}\n");
    auto carriageReturn = with({"--selection-pattern", ";\\nint (twice)"});
    check(!llvm::StringRef(carriageReturn.errors).contains("pattern-not-found"),
          "a lone carriage return matches \\n: " + carriageReturn.errors);

    auto explained = run(workspace, {"explain-refusal", "comment-lost", "--json"});
    check(explained.exitCode == 0 && llvm::json::parse(explained.output), "explain-refusal --json");
    check(run(workspace, {"explain-refusal", "nothing"}).exitCode == 2, "explain-refusal of an unknown code");

    write(workspace.main, Program);
    auto applied = with({"--at", "1:5", "--apply"});
    check(applied.exitCode == 0 && llvm::StringRef(applied.output).trim() == "applied changes to 1 file(s)",
          "--apply says how many files changed: " + applied.output);
}

void testCommitMessage() {
    TestWorkspace workspace;
    auto rename = [&](std::vector<std::string> more) {
        std::vector<std::string> arguments{"rename", "--workspace", workspace.root, "--file",  "main.cpp",
                                           "--at",   "1:5",         "--new-name",   "doubled", "--experimental"};
        arguments.insert(arguments.end(), more.begin(), more.end());
        return run(workspace, arguments);
    };
    const char *subject = ". r Rename `twice` -> `doubled`";
    auto plain = rename({});
    check(!llvm::StringRef(plain.output).contains(subject), "no message unless asked: " + plain.output);
    auto withMessage = rename({"--commit-message"});
    std::string output = withMessage.output;
    llvm::erase(output, '\r');
    check(llvm::StringRef(output).contains(std::string("\n\n") + subject +
                                           "\n\nBehavior-preserving Rename across 1 "
                                           "file (2 references).\n\nRefactor: rename "
                                           "cpp main.cpp:1:5 {\"newName\":\"doubled\"}\n"
                                           "Refactor-Tool: riktig-cpp "),
          "--commit-message prints the message after the diff: " + output);

    auto withoutMessage = llvm::json::parse(rename({"--json"}).output);
    check(withoutMessage && !withoutMessage->getAsObject()->get("commit"), "--json has no message unless asked");
    auto result = llvm::json::parse(rename({"--json", "--commit-message"}).output);
    const auto *commit = result ? result->getAsObject()->getObject("commit") : nullptr;
    check(commit && commit->getString("subject") == subject && commit->getString("body") &&
              commit->getString("trailer"),
          "--json --commit-message has the message as commit");
}

// Also on Windows, where the arguments of a process are not in UTF-8.
void testArgumentsThatAreNotAscii() {
    TestWorkspace workspace;
    auto directory = join(workspace.root, "gr\u00f6\u00dfe \u4e2d");
    llvm::sys::fs::create_directory(directory);
    auto file = join(directory, "\u03c0.cpp");
    write(file, Program);
    Value commands = Array{Object{{.K = "directory", .V = directory},
                                  {.K = "file", .V = "\u03c0.cpp"},
                                  {.K = "arguments", .V = Array{"clang++", "-std=c++20", "-c", "\u03c0.cpp"}}}};
    write(join(directory, "compile_commands.json"), llvm::formatv("{0}", commands).str());
    auto applied = run(workspace, {"rename", "--workspace", directory, "--file", "\u03c0.cpp", "--selection-pattern",
                                   "int (twice)\\(int .*?\\)", "--new-name", "doubled", "--experimental", "--apply"});
    check(applied.exitCode == 0, "a path that is not ASCII is found: " + applied.errors);
    check(read(file) == Renamed, "and its file is changed");

    // A pattern that is also a wildcard for the files of the current directory stays as it is.
    auto wildcard = run(workspace, {"rename", "--workspace", directory, "--file", "\u03c0.cpp", "--at", "1:5",
                                    "--selection-pattern", "*", "--new-name", "tripled", "--experimental"});
    check(llvm::StringRef(wildcard.errors).contains("invalid-selection-pattern"),
          "a pattern is not expanded to file names: " + wildcard.errors);
}

// A preview is a unified diff of the changed lines and three lines around them.
void testPreview() {
    TestWorkspace workspace;
    std::string unchanged = "// 2\n// 3\n// 4\n// 5\n// 6\n// 7\n// 8\n// 9\n// 10\n";
    write(workspace.main,
          "int twice(int value) { return value * 2; }\n" + unchanged + "int main() { return twice(0); }");
    auto preview = run(workspace, {"rename", "--workspace", workspace.root, "--file", "main.cpp", "--at", "1:5",
                                   "--new-name", "doubled", "--experimental"});
    const char *expected = "--- a/main.cpp\n"
                           "+++ b/main.cpp\n"
                           "@@ -1,4 +1,4 @@\n"
                           "-int twice(int value) { return value * 2; }\n"
                           "+int doubled(int value) { return value * 2; }\n"
                           " // 2\n"
                           " // 3\n"
                           " // 4\n"
                           "@@ -8,4 +8,4 @@\n"
                           " // 8\n"
                           " // 9\n"
                           " // 10\n"
                           "-int main() { return twice(0); }\n"
                           "\\ No newline at end of file\n"
                           "+int main() { return doubled(0); }\n"
                           "\\ No newline at end of file\n";
    std::string output = llvm::StringRef(preview.output).str();
    llvm::erase(output, '\r');
    check(preview.exitCode == 0 && output == expected, "the preview shows only the changes: " + output);
}

// Creating a link needs a privilege on Windows that a test may not have.
bool createLink(const std::string &target, const std::string &link) {
    std::error_code error;
    std::filesystem::create_symlink(std::filesystem::path(target), std::filesystem::path(link), error);
    return !error;
}

llvm::Expected<Outcome> renameThroughLibrary(const TestWorkspace &workspace) {
    return runRequest(Request{
        .refactoring = "rename",
        .workspace = workspace.root,
        .location = {.file = "main.cpp", .start = std::nullopt, .end = std::nullopt, .selectionPattern = "int (twice)"},
        .options = Object{{.K = "newName", .V = "doubled"}, {.K = "experimental", .V = true}},
    });
}

// Why writing the edits of the outcome is refused, or nothing.
std::string writeProblem(Outcome &outcome) {
    auto files = editedFiles(*outcome.workspace, outcome.result.edits);
    if (!files) {
        return llvm::toString(files.takeError());
    }
    auto error = writeFiles(*outcome.workspace, *files);
    return error ? llvm::toString(std::move(error)) : "";
}

void testChangedFileIsNotWritten() {
    TestWorkspace workspace;
    auto outcome = renameThroughLibrary(workspace);
    check(static_cast<bool>(outcome) && outcome->result.succeeded, "the rename succeeds");
    std::string changed = "// someone else's change\n" + std::string(Program);
    write(workspace.main, changed);
    check(llvm::StringRef(writeProblem(*outcome)).contains("changed"), "a changed file is not written over");
    check(read(workspace.main) == changed, "the change is kept");
}

void testLinkOutOfTheWorkspaceIsNotWrittenThrough() {
    TestWorkspace workspace;
    std::string target = join(workspace.outside, "main.cpp");
    write(target, Program);
    llvm::sys::fs::remove(workspace.main);
    if (!createLink(target, workspace.main)) {
        llvm::outs() << "Skipped: this system does not let the test create symbolic links.\n";
        return;
    }
    auto applied = callOnce(workspace, "rename", renameArguments(workspace, true));
    check(applied.getBoolean("isError") == true && llvm::StringRef(text(applied)).contains("symbolic link"),
          "MCP does not write through a link out of the workspace: " + text(applied));
    auto commandLine = run(workspace, {"rename", "--workspace", workspace.root, "--file", "main.cpp", "--at", "1:5",
                                       "--new-name", "doubled", "--experimental", "--apply"});
    check(commandLine.exitCode == 2 && llvm::StringRef(commandLine.errors).contains("symbolic link"),
          "nor does the command line: " + commandLine.errors);
    check(read(target) == Program, "the file outside is unchanged");

    // A link that stays inside the workspace is fine.
    std::string inside = join(workspace.root, "real.cpp");
    write(inside, Program);
    llvm::sys::fs::remove(workspace.main);
    createLink(inside, workspace.main);
    auto kept = callOnce(workspace, "rename", renameArguments(workspace, true));
    check(kept.getBoolean("isError") == false && read(inside) == Renamed,
          "a link inside the workspace is written through: " + text(kept));
}

void testPrecompiledHeaderIsReadAsItsSource() {
    TestWorkspace workspace;
    write(join(workspace.root, "pch.h"), "int twice(int value) { return value * 2; }\n");
    write(workspace.main, "int main() { return twice(0); }\n");
    Value commands = Array{Object{{.K = "directory", .V = workspace.root},
                                  {.K = "file", .V = "main.cpp"},
                                  {.K = "command",
                                   .V = "clang++ -std=c++20 -Xclang -include-pch -Xclang pch.h.pch -Xclang -include "
                                        "-Xclang pch.h -c main.cpp"}}};
    write(join(workspace.root, "compile_commands.json"), llvm::formatv("{0}", commands).str());
    auto applied = callOnce(workspace, "rename", renameArguments(workspace, true, true, "main.cpp", "return (twice)"));
    check(applied.getBoolean("isError") == false &&
              llvm::StringRef(read(join(workspace.root, "pch.h"))).contains("int doubled("),
          "a precompiled header is read as the header that it is made from: " + text(applied));
}

void testFileWithSeveralNamesIsNotEdited() {
    TestWorkspace workspace;
    std::error_code error;
    std::filesystem::create_hard_link(std::filesystem::path(workspace.main),
                                      std::filesystem::path(join(workspace.outside, "same.cpp")), error);
    if (error) {
        llvm::outs() << "Skipped: this system does not let the test create hard links.\n";
        return;
    }
    auto refused = callOnce(workspace, "rename", renameArguments(workspace, true));
    check(refusalCode(refused) == "several-file-names", "a hard link is not edited: " + text(refused));
    check(read(workspace.main) == Program, "and is unchanged");
}

void testNewCommentFromStdin() {
    TestWorkspace workspace;
    write(workspace.main, "// one\nint main() { return 0; }\n");
    std::vector<std::string> change{"change-comment",      "--workspace", workspace.root, "--file",     "main.cpp",
                                    "--selection-pattern", "(// one)",    "--apply",      "--new-text", "-",
                                    "--experimental"};
    auto applied = run(workspace, change, "// \u4e00\n// two\n");
    check(applied.exitCode == 0, "a comment is read from stdin: " + applied.errors);
    check(read(workspace.main) == "// \u4e00\n// two\nint main() { return 0; }\n",
          "both lines are written: " + read(workspace.main));

    change[6] = "(// \u4e00\n// two)";
    auto empty = run(workspace, change);
    check(empty.exitCode == 1 && llvm::StringRef(empty.errors).contains("new-text-not-one-comment"),
          "an empty new text is refused: " + empty.errors);
    auto invalid = run(workspace, change, "// \xE9");
    check(invalid.exitCode == 2, "stdin that is not UTF-8 is an error: " + invalid.errors);

    auto changed = callOnce(
        workspace, "change_comment",
        Object{
            {.K = "workspace", .V = workspace.root},
            {.K = "location", .V = Object{{.K = "file", .V = "main.cpp"}, {.K = "selectionPattern", .V = change[6]}}},
            {.K = "options", .V = Object{{.K = "experimental", .V = true}, {.K = "newText", .V = "/* a */"}}},
            {.K = "apply", .V = true}});
    check(read(workspace.main) == "/* a */\nint main() { return 0; }\n",
          "the MCP server takes newText: " + text(changed));
}

// In another encoding, the last byte of a character can be a backslash, or make one with the line break.
void testNewCommentThatTheEncodingCannotHold() {
    TestWorkspace workspace;
    auto change = [&](llvm::StringRef source, llvm::StringRef command, llvm::StringRef newText) {
        write(workspace.main, source);
        Value commands = Array{Object{
            {.K = "directory", .V = workspace.root}, {.K = "file", .V = "main.cpp"}, {.K = "command", .V = command}}};
        write(join(workspace.root, "compile_commands.json"), llvm::formatv("{0}", commands).str());
        return run(workspace, {"change-comment", "--workspace", workspace.root, "--file", "main.cpp",
                               "--selection-pattern", "(// one)", "--new-text", newText.str(), "--experimental"})
            .errors;
    };
    const std::string plain = "// one\nint main() { return 0; }\n";
    const std::string latin1 = plain + "// caf\xE9\n";
    auto isRefused = [](llvm::StringRef errors) { return errors.contains("code-would-change"); };
    check(isRefused(change(latin1, "clang++ -c main.cpp", "// \u00e9")), "the file is not in UTF-8");
    check(change(latin1, "clang++ -c main.cpp", "// two").empty(), "ASCII is the same in both encodings");
    check(isRefused(change(plain, "cl /c main.cpp", "// \u00e9")), "MSVC reads the code page of the system");
    check(change(plain, "cl /utf-8 /c main.cpp", "// \u00e9").empty(), "MSVC is told that it is UTF-8");
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        llvm::errs() << "Usage: interface-test <riktig-cpp>\n";
        return 2;
    }
    tool = argv[1];
    testProtocol();
    testToolCalls();
    testDeeplyNestedMessage();
    testCommandLine();
    testCommitMessage();
    testArgumentsThatAreNotAscii();
    testPreview();
    testChangedFileIsNotWritten();
    testLinkOutOfTheWorkspaceIsNotWrittenThrough();
    testPrecompiledHeaderIsReadAsItsSource();
    testFileWithSeveralNamesIsNotEdited();
    testNewCommentFromStdin();
    testNewCommentThatTheEncodingCannotHold();
    return failures == 0 ? 0 : 1;
}
