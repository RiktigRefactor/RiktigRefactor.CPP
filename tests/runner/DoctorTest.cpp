// Usage: riktig-cpp-doctor-test <approved report>
// Runs doctor against fake environments in temporary directories and compares what it prints with the approved text.

#include "Doctor.h"

#include "llvm/Support/FileSystem.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/Path.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

namespace {

using namespace riktig;

using DistTags = llvm::Expected<std::map<std::string, std::string>>;

struct Machine {
    std::string root;
    std::map<std::string, std::string> variables;
    std::string currentDirectory;
    bool gitIsOnPath = true;
    std::function<DistTags()> fetchDistTags = [] { return std::map<std::string, std::string>{{"latest", "0.1.1"}}; };

    [[nodiscard]] DoctorEnvironment environment() const {
        return {
            .toolVersion = "0.1.1",
            .operatingSystem = "Windows 10.0.26300",
            .runtime = "clang 23.1.6",
            .currentDirectory = currentDirectory.empty() ? root : currentDirectory,
            .homeDirectory = path("home"),
            .getVariable = [this](const std::string &name) -> std::optional<std::string> {
                auto found = variables.find(name);
                if (found == variables.end()) {
                    return std::nullopt;
                }
                return found->second;
            },
            .fetchDistTags = fetchDistTags,
            .gitIsOnPath = [this] { return gitIsOnPath; },
        };
    }

    [[nodiscard]] std::string path(const std::string &relative) const {
        llvm::SmallString<256> result(root);
        llvm::sys::path::append(result, relative);
        return std::string(result);
    }

    void makeDirectory(const std::string &relative) const { llvm::sys::fs::create_directories(path(relative)); }

    void writeFile(const std::string &relative, const std::string &text) const {
        makeDirectory(std::string(llvm::sys::path::parent_path(relative)));
        std::ofstream(path(relative), std::ios::binary) << text;
    }

    void writeWorkspace(const std::string &directory) const {
        llvm::json::Array database{llvm::json::Object{
            {"directory", path(directory)}, {"command", "clang++ -c main.cpp"}, {"file", "main.cpp"}}};
        writeFile(directory + "/compile_commands.json", llvm::formatv("{0}", llvm::json::Value(std::move(database))));
    }

    void writeSkill(const std::string &claudeDirectory) const {
        writeFile(claudeDirectory + "/skills/riktig-cpp/SKILL.md", "---\nname: riktig-cpp\n---\n");
    }
};

std::string approvable(const Machine &machine, std::string text) {
    std::string root = machine.root;
    for (char &character : root) {
        if (character == '\\') {
            character = '/';
        }
    }
    // JSON writes a Windows path's backslash escaped, as two.
    for (size_t at = text.find("\\\\"); at != std::string::npos; at = text.find("\\\\", at)) {
        text.replace(at, 2, "/");
    }
    for (char &character : text) {
        if (character == '\\') {
            character = '/';
        }
    }
    for (size_t at = text.find(root); at != std::string::npos; at = text.find(root, at)) {
        text.replace(at, root.size(), "<root>");
    }
    return text;
}

// The blocks of a rendered report that start with one of the headings.
std::string onlySections(const std::string &report, const std::vector<std::string> &headings) {
    std::string kept;
    size_t start = 0;
    while (start < report.size()) {
        size_t end = report.find("\n\n", start);
        end = end == std::string::npos ? report.size() : end + 2;
        std::string block = report.substr(start, end - start);
        for (const auto &heading : headings) {
            if (block.starts_with(heading + "\n")) {
                kept += block;
            }
        }
        start = end;
    }
    return kept;
}

struct Run {
    std::string output;
    int exitCode;
};

Run runDoctor(const Machine &machine, std::optional<std::string> workspace, bool json = false) {
    if (workspace) {
        workspace = machine.path(*workspace);
    }
    auto report = checkDoctor(workspace, machine.environment());
    std::string text = json ? llvm::formatv("{0:2}", report.toJson()).str() + "\n" : report.render();
    return {approvable(machine, text), report.workspaceFailed() ? 2 : 0};
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        std::cerr << "Usage: riktig-cpp-doctor-test <approved report>\n";
        return 2;
    }
    llvm::SmallString<256> temporary;
    if (llvm::sys::fs::createUniqueDirectory("riktig-cpp-doctor", temporary)) {
        std::cerr << "Cannot create a temporary directory\n";
        return 2;
    }
    std::string actual;
    auto record = [&actual](const std::string &name, const Run &run, const std::vector<std::string> &headings = {}) {
        actual += "=== " + name + " (exit code " + std::to_string(run.exitCode) + ") ===\n" +
                  (headings.empty() ? run.output : onlySections(run.output, headings)) + "\n";
    };
    auto freshMachine = [&temporary](const std::string &name) {
        Machine machine;
        machine.root = std::string(temporary) + "/" + name;
        llvm::sys::fs::create_directories(machine.root);
        return machine;
    };

    {
        auto machine = freshMachine("no-workspace");
        record("without a workspace", runDoctor(machine, std::nullopt));
    }
    {
        auto machine = freshMachine("good");
        machine.writeWorkspace("project/build");
        machine.makeDirectory("project/.git");
        record("a workspace that loads, in a git repository",
               runDoctor(machine, "project/build/compile_commands.json"));
        record("the same, with the directory as the workspace", runDoctor(machine, "project/build"), {"Workspace"});
        record("the same, as JSON", runDoctor(machine, "project/build", /*json=*/true));
    }
    {
        auto machine = freshMachine("missing");
        machine.makeDirectory("project/build");
        record("a workspace without compile_commands.json", runDoctor(machine, "project/build"), {"Workspace"});
    }
    {
        auto machine = freshMachine("not-git");
        machine.writeWorkspace("project");
        record("a workspace outside a git repository", runDoctor(machine, "project"), {"Git"});
        machine.makeDirectory("project/.git");
        machine.gitIsOnPath = false;
        record("git is not on the path", runDoctor(machine, "project"), {"Git"});
    }
    {
        auto machine = freshMachine("newer");
        machine.fetchDistTags = [] { return std::map<std::string, std::string>{{"latest", "0.2.0"}}; };
        record("a newer version", runDoctor(machine, std::nullopt), {"Newer version"});
        machine.fetchDistTags = [] {
            return std::map<std::string, std::string>{{"latest", "0.1.1"}, {"next", "0.1.2-main.4"}};
        };
        record("a newer prerelease is ignored for a release", runDoctor(machine, std::nullopt), {"Newer version"});
        machine.fetchDistTags = []() -> DistTags {
            return llvm::createStringError(std::errc::io_error, "connection refused");
        };
        record("an unreachable registry", runDoctor(machine, std::nullopt), {"Newer version"});
        machine.fetchDistTags = []() -> DistTags {
            return llvm::createStringError(std::errc::io_error, "curl: (22) The requested URL returned error: 404");
        };
        record("a tool that is not on npm", runDoctor(machine, std::nullopt), {"Newer version"});
        for (const char *variable : {"CI", "NO_UPDATE_NOTIFIER", "RIKTIG_NO_UPDATE_CHECK"}) {
            Machine skipping = machine;
            skipping.variables[variable] = "1";
            skipping.fetchDistTags = []() -> DistTags {
                std::cerr << "The registry must not be asked\n";
                std::exit(1);
            };
            record(std::string("skipped because ") + variable + " is set", runDoctor(skipping, std::nullopt),
                   {"Newer version"});
        }
    }
    {
        auto machine = freshMachine("skill-found");
        machine.variables["CLAUDECODE"] = "1";
        machine.makeDirectory("project/.git");
        machine.writeSkill("project/.claude");
        machine.writeSkill("home/.claude");
        machine.currentDirectory = machine.path("project/src");
        machine.makeDirectory("project/src");
        record("the skill in the project and in the home directory", runDoctor(machine, std::nullopt), {"Skill"});
    }
    {
        auto machine = freshMachine("skill-config-dir");
        machine.variables["CLAUDECODE"] = "1";
        machine.variables["CLAUDE_CONFIG_DIR"] = machine.path("elsewhere");
        machine.writeSkill("elsewhere");
        machine.writeSkill("home/.claude");
        record("CLAUDE_CONFIG_DIR replaces the home directory's .claude", runDoctor(machine, std::nullopt), {"Skill"});
    }
    {
        auto machine = freshMachine("skill-above-git-root");
        machine.variables["CLAUDECODE"] = "1";
        machine.writeSkill(".claude");
        machine.makeDirectory("project/.git");
        machine.currentDirectory = machine.path("project");
        record("a skill above the git root is not looked for", runDoctor(machine, std::nullopt), {"Skill"});
    }
    {
        auto machine = freshMachine("skill-not-found");
        machine.variables["CLAUDECODE"] = "1";
        record("no skill anywhere", runDoctor(machine, std::nullopt), {"Skill"});
    }
    {
        auto machine = freshMachine("skill-not-claude-code");
        machine.writeSkill("home/.claude");
        record("not under Claude Code", runDoctor(machine, std::nullopt), {"Skill"});
    }

    llvm::sys::fs::remove_directories(temporary);
    std::ifstream approvedFile(argv[1], std::ios::binary);
    std::stringstream approvedBuffer;
    approvedBuffer << approvedFile.rdbuf();
    if (actual != approvedBuffer.str()) {
        std::cerr << "Report differs from " << argv[1] << ". Actual:\n" << actual;
        return 1;
    }
    return 0;
}
