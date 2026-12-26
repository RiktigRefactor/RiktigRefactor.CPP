// `--commit`, run as a process in real git repositories.
// Usage: riktig-cpp-commit-test <riktig-cpp>

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"

#include <cstdlib>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace fs = llvm::sys::fs;
using llvm::json::Array;
using llvm::json::Object;

namespace {

int failures = 0;
std::string tool;
std::string currentTest;

void check(bool holds, const llvm::Twine &message) {
    if (!holds) {
        llvm::errs() << "FAILED: " << currentTest << ": " << message << "\n";
        ++failures;
    }
}

void write(const std::string &file, llvm::StringRef text) {
    fs::create_directories(llvm::sys::path::parent_path(file));
    std::error_code error;
    llvm::raw_fd_ostream out(file, error);
    out << text;
}

std::string read(const std::string &file) {
    auto buffer = llvm::MemoryBuffer::getFile(file);
    return buffer ? (*buffer)->getBuffer().str() : "(no file " + file + ")";
}

// An empty value removes the variable.
void setEnvironmentVariable(const char *name, const char *value) {
#ifdef _WIN32
    _putenv_s(name, value);
#else
    if (*value) {
        setenv(name, value, 1);
    } else {
        unsetenv(name);
    }
#endif
}

struct Run {
    int exitCode;
    std::string output;
    std::string errors;
};

const std::string Program = "int twice(int value) { return value * 2; }\n\nint main() { return twice(0); }\n";
const std::string Renamed = "int doubled(int value) { return value * 2; }\n\nint main() { return doubled(0); }\n";
const char *const Subject = ". r Rename `twice` -> `doubled`";

// A directory with a space in its name, deleted at the end.
struct TemporaryDirectory {
    TemporaryDirectory() {
        llvm::SmallString<256> unique;
        fs::createUniqueDirectory("riktig-cpp commit", unique);
        llvm::SmallString<256> real;
        fs::real_path(unique, real);
        llvm::sys::path::native(real, llvm::sys::path::Style::posix);
        name = std::string(real);
    }
    ~TemporaryDirectory() { fs::remove_directories(name); }
    TemporaryDirectory(const TemporaryDirectory &) = delete;
    TemporaryDirectory &operator=(const TemporaryDirectory &) = delete;

    std::string name;
};

Run run(const std::string &program, const std::vector<std::string> &arguments) {
    TemporaryDirectory scratch;
    std::string output = scratch.name + "/out";
    std::string errors = scratch.name + "/err";
    std::vector<llvm::StringRef> command{program};
    command.insert(command.end(), arguments.begin(), arguments.end());
    std::optional<llvm::StringRef> redirects[] = {llvm::StringRef(), llvm::StringRef(output), llvm::StringRef(errors)};
    int exitCode = llvm::sys::ExecuteAndWait(program, command, std::nullopt, redirects, /*SecondsToWait=*/120);
    return {.exitCode = exitCode, .output = read(output), .errors = read(errors)};
}

Run tryGit(const std::string &directory, std::vector<std::string> arguments) {
    static const std::string program = *llvm::sys::findProgramByName("git");
    arguments.insert(arguments.begin(), {"-C", directory});
    return run(program, arguments);
}

std::string git(const std::string &directory, const std::vector<std::string> &arguments) {
    auto done = tryGit(directory, arguments);
    check(done.exitCode == 0, "git " + llvm::join(arguments, " ") + ": " + done.output + done.errors);
    return done.output;
}

// A repository with a workspace in it: the program, and a compile_commands.json that git does not know.
struct Repository {
    explicit Repository(const std::string &below = "", llvm::StringRef text = Program)
        : top(directory.name + "/repo"), workspace(below.empty() ? top : top + "/" + below) {
        write(workspace + "/main.cpp", text);
        writeCompileCommands(workspace, "main.cpp");
        write(top + "/notes.txt", "committed\n");
        initialize(top);
        git(top, {"add", "main.cpp", "notes.txt"}, below);
        git(top, {"commit", "-q", "-m", "first"});
    }

    static void git(const std::string &directory, std::vector<std::string> arguments, const std::string &below) {
        if (!below.empty()) {
            llvm::replace(arguments, std::string("main.cpp"), below + "/main.cpp");
        }
        ::git(directory, arguments);
    }
    static void git(const std::string &directory, const std::vector<std::string> &arguments) {
        ::git(directory, arguments);
    }

    static void initialize(const std::string &directory) {
        ::git(directory, {"init", "-q", "-b", "main"});
        configure(directory);
    }

    static void configure(const std::string &directory) {
        for (const auto &[name, value] : std::map<std::string, std::string>{{"user.name", "Test"},
                                                                            {"user.email", "test@example.com"},
                                                                            {"commit.gpgsign", "false"},
                                                                            {"core.autocrlf", "false"}}) {
            ::git(directory, {"config", name, value});
        }
    }

    static void writeCompileCommands(const std::string &directory, const std::string &file,
                                     const std::string &buildDirectory = "") {
        llvm::json::Value commands = Array{Object{
            {"directory", directory}, {"file", file}, {"arguments", Array{"clang++", "-std=c++20", "-c", file}}}};
        write((buildDirectory.empty() ? directory : buildDirectory) + "/compile_commands.json",
              llvm::formatv("{0}", commands).str());
    }

    [[nodiscard]] Run rename(const std::vector<std::string> &flags = {"--commit"}, const std::string &file = "main.cpp",
                             const std::string &database = "") const {
        std::vector<std::string> arguments{"rename",        "--workspace", database.empty() ? workspace : database,
                                           "--file",        file,          "--selection-pattern",
                                           "int (twice)",   "--new-name",  "doubled",
                                           "--experimental"};
        arguments.insert(arguments.end(), flags.begin(), flags.end());
        return run(tool, arguments);
    }

    [[nodiscard]] std::string head() const { return ::git(top, {"rev-parse", "HEAD"}); }
    [[nodiscard]] std::string status() const { return ::git(top, {"status", "--porcelain", "--untracked-files=all"}); }

    // The exit code is 1, nothing is written and nothing is committed.
    void expectRefusal(llvm::StringRef code, llvm::StringRef message, const std::string &file = "main.cpp",
                       const std::string &database = "") const {
        auto headBefore = head();
        auto statusBefore = status();
        auto textBefore = read(workspace + "/" + file);
        auto result = rename({"--commit"}, file, database);
        check(result.exitCode == 1, "it is refused: " + result.output + result.errors);
        check(llvm::StringRef(result.errors).contains(("Refused (" + code + ")").str()),
              "with " + code + ": " + result.errors);
        check(llvm::StringRef(result.errors).contains(message), "and says " + message + ": " + result.errors);
        check(read(workspace + "/" + file) == textBefore, "nothing is written");
        check(head() == headBefore, "nothing is committed");
        check(status() == statusBefore, "and nothing is staged: " + status());
    }

    void expectCommit(const Run &result, const std::string &repository = "") const {
        const auto &where = repository.empty() ? top : repository;
        check(result.exitCode == 0, "it succeeds: " + result.output + result.errors);
        check(llvm::StringRef(::git(where, {"log", "-1", "--format=%s"})).trim() == Subject, "the change is committed");
    }

    void addPreCommitHook(const std::string &script) const {
        auto hook = top + "/.git/hooks/pre-commit";
        write(hook, "#!/bin/sh\n" + script + "\n");
        fs::setPermissions(hook, fs::all_all);
    }

    TemporaryDirectory directory;
    std::string top;
    std::string workspace;
};

std::string committedFiles(const std::string &directory) {
    return llvm::StringRef(git(directory, {"-c", "core.quotePath=false", "show", "--name-only", "--format=", "HEAD"}))
        .trim()
        .str();
}

const std::map<std::string, std::function<void()>> Tests{
    {"commits the change with the generated message",
     [] {
         Repository repository;
         auto result = repository.rename();
         repository.expectCommit(result);
         check(read(repository.workspace + "/main.cpp") == Renamed, "the change is applied");
         std::string log = git(repository.top, {"log", "-1", "--format=%B"});
         auto message = llvm::StringRef(log).trim();
         check(message.starts_with(std::string(Subject) +
                                   "\n\nBehavior-preserving Rename across 1 file (2 references).\n\n"
                                   "Refactor: rename cpp main.cpp:1:5 {\"newName\":\"doubled\"}\n"
                                   "Refactor-Tool: riktig-cpp "),
               "the message is that of --commit-message: " + message);
         check(committedFiles(repository.top) == "main.cpp", "only the edited file is committed");
         std::string output = result.output;
         llvm::erase(output, '\r');
         check(llvm::StringRef(output).trim().ends_with(message), "the message is printed: " + output);
     }},
    {"leaves other changes as they were",
     [] {
         Repository repository;
         write(repository.top + "/staged.txt", "staged\n");
         git(repository.top, {"add", "staged.txt"});
         write(repository.top + "/notes.txt", "changed\n");
         write(repository.top + "/untracked.txt", "untracked\n");
         repository.expectCommit(repository.rename());
         check(committedFiles(repository.top) == "main.cpp", "only the edited file is committed");
         check(repository.status() == " M notes.txt\nA  staged.txt\n?? compile_commands.json\n?? untracked.txt\n",
               "the rest is as it was: " + repository.status());
     }},
    {"is refused when the file to edit has an unstaged change",
     [] {
         Repository repository;
         write(repository.workspace + "/main.cpp", Program + "// more\n");
         repository.expectRefusal("uncommitted-changes", " M main.cpp");
     }},
    {"is refused when the file to edit has a staged change",
     [] {
         Repository repository;
         write(repository.workspace + "/main.cpp", Program + "// more\n");
         git(repository.top, {"add", "main.cpp"});
         repository.expectRefusal("uncommitted-changes", "M  main.cpp");
     }},
    {"is refused when the file to edit is not tracked",
     [] {
         Repository repository;
         git(repository.top, {"rm", "-q", "--cached", "main.cpp"});
         git(repository.top, {"commit", "-q", "-m", "untrack"});
         repository.expectRefusal("uncommitted-changes", "?? main.cpp");
     }},
    {"is refused when the file to edit is ignored",
     [] {
         Repository repository;
         git(repository.top, {"rm", "-q", "--cached", "main.cpp"});
         write(repository.top + "/.gitignore", "main.cpp\n");
         git(repository.top, {"add", ".gitignore"});
         git(repository.top, {"commit", "-q", "-m", "ignore"});
         repository.expectRefusal("uncommitted-changes", "main.cpp (not tracked here");
     }},
    {"is refused when git overlooks changes of the file to edit",
     [] {
         Repository repository;
         git(repository.top, {"update-index", "--assume-unchanged", "main.cpp"});
         repository.expectRefusal("uncommitted-changes", "told to overlook");
     }},
    {"is refused when another source or build file is not committed",
     [] {
         for (const char *file : {"other.h", "CMakeLists.txt", "cmake/flags.cmake", "config.h.in"}) {
             Repository repository;
             write(repository.top + "/" + file, "\n");
             repository.expectRefusal("uncommitted-changes", std::string("?? ") + file);
         }
     }},
    {"is refused when a source file is deleted",
     [] {
         Repository repository;
         write(repository.top + "/other.h", "\n");
         git(repository.top, {"add", "other.h"});
         git(repository.top, {"commit", "-q", "-m", "other"});
         fs::remove(repository.top + "/other.h");
         repository.expectRefusal("uncommitted-changes", " D other.h");
     }},
    {"is refused when a file that the program includes is not committed, whatever its name",
     [] {
         Repository repository("", "#include \"table.txt\"\n" + Program);
         write(repository.top + "/table.txt", "// values\n");
         repository.expectRefusal("uncommitted-changes", "?? table.txt");
     }},
    {"is refused when a file outside the workspace that it includes is not committed",
     [] {
         Repository repository("app", "#include \"../table.txt\"\n" + Program);
         write(repository.top + "/table.txt", "// values\n");
         repository.expectRefusal("uncommitted-changes", "?? table.txt");
     }},
    {"is not stopped by ignored files and build output",
     [] {
         Repository repository;
         write(repository.top + "/.gitignore", "ignored.cpp\n");
         git(repository.top, {"add", ".gitignore"});
         git(repository.top, {"commit", "-q", "-m", "ignore"});
         write(repository.top + "/ignored.cpp", "\n");
         write(repository.top + "/build/CMakeCache.txt", "\n");
         write(repository.top + "/build/generated/version.h", "\n");
         write(repository.top + "/build/Makefile", "\n");
         repository.expectCommit(repository.rename());
     }},
    {"is refused when a tracked compile_commands.json has changed",
     [] {
         Repository repository;
         write(repository.top + "/compile_commands.json", "[]\n");
         git(repository.top, {"add", "compile_commands.json"});
         git(repository.top, {"commit", "-q", "-m", "commands"});
         Repository::writeCompileCommands(repository.workspace, "main.cpp");
         repository.expectRefusal("uncommitted-changes", " M compile_commands.json");
     }},
    {"works with a build directory beside the repository",
     [] {
         Repository repository;
         auto build = repository.directory.name + "/build";
         Repository::writeCompileCommands(repository.workspace, "main.cpp", build);
         repository.expectCommit(repository.rename({"--commit"}, "repo/main.cpp", build));
         check(committedFiles(repository.top) == "main.cpp", "only the edited file is committed");
     }},
    {"is refused outside a git repository",
     [] {
         TemporaryDirectory directory;
         write(directory.name + "/main.cpp", Program);
         Repository::writeCompileCommands(directory.name, "main.cpp");
         auto result = run(tool, {"rename", "--workspace", directory.name, "--file", "main.cpp", "--at", "1:5",
                                  "--new-name", "doubled", "--experimental", "--commit", "--json"});
         check(result.exitCode == 1 && llvm::StringRef(result.output).contains("not-a-git-repository"),
               "it is refused: " + result.output + result.errors);
         check(read(directory.name + "/main.cpp") == Program, "nothing is written");
     }},
    {"is refused while a merge, cherry-pick or revert is in progress",
     [] {
         for (std::string operation : {"merge", "cherry-pick", "revert"}) {
             Repository repository;
             auto commitNotes = [&](const std::string &text) {
                 write(repository.top + "/notes.txt", text);
                 git(repository.top, {"commit", "-q", "-a", "-m", text});
             };
             git(repository.top, {"checkout", "-q", "-b", "side"});
             commitNotes("side\n");
             git(repository.top, {"checkout", "-q", "main"});
             commitNotes("main\n");
             if (operation == "revert") {
                 commitNotes("later\n");
             }
             auto started = tryGit(repository.top, {operation, operation == "revert" ? "HEAD~1" : "side"});
             check(started.exitCode != 0, operation + " stops at a conflict");
             repository.expectRefusal("uncommitted-changes", "A " + operation + " is in progress");
             write(repository.top + "/notes.txt", "resolved\n");
             git(repository.top, {"add", "notes.txt"});
             repository.expectRefusal("uncommitted-changes", "A " + operation + " is in progress");
         }
     }},
    {"commits on a detached HEAD, and in a rebase that stopped to edit a commit",
     [] {
         Repository repository;
         write(repository.top + "/notes.txt", "second\n");
         git(repository.top, {"commit", "-q", "-a", "-m", "second"});
         git(repository.top, {"-c", "sequence.editor=sed -i.bak s/^pick/edit/", "rebase", "-q", "-i", "HEAD~1"});
         repository.expectCommit(repository.rename());
     }},
    {"works below the top of the repository, with spaces and names that are not ASCII",
     [] {
         Repository repository("my app/größe [1]");
         write(repository.top + "/staged.txt", "staged\n");
         git(repository.top, {"add", "staged.txt"});
         repository.expectCommit(repository.rename());
         check(committedFiles(repository.top) == "my app/größe [1]/main.cpp",
               "only the edited file is committed: " + committedFiles(repository.top));
     }},
    {"keeps Windows line endings, also where git converts them",
     [] {
         auto withCarriageReturns = [](std::string text) {
             for (size_t at = 0; (at = text.find('\n', at)) != std::string::npos; at += 2) {
                 text.insert(at, "\r");
             }
             return text;
         };
         Repository repository("", withCarriageReturns(Program));
         git(repository.top, {"config", "core.autocrlf", "true"});
         git(repository.top, {"add", "--renormalize", "main.cpp"});
         git(repository.top, {"commit", "-q", "-m", "normalize"});
         repository.expectCommit(repository.rename());
         check(read(repository.workspace + "/main.cpp") == withCarriageReturns(Renamed), "on disk they stay");
         check(git(repository.top, {"show", "HEAD:main.cpp"}) == Renamed, "in the commit git converts them");
     }},
    {"works in a linked worktree",
     [] {
         Repository repository;
         auto worktree = repository.directory.name + "/linked";
         git(repository.top, {"worktree", "add", "-q", "-b", "other", worktree});
         Repository::writeCompileCommands(worktree, "main.cpp");
         auto headBefore = repository.head();
         repository.expectCommit(repository.rename({"--commit"}, "main.cpp", worktree), worktree);
         check(repository.head() == headBefore, "the other work tree stays as it was");
     }},
    {"commits in the submodule that the workspace is, and not in one that the workspace has",
     [] {
         Repository library;
         Repository repository;
         git(repository.top, {"-c", "protocol.file.allow=always", "submodule", "add", "-q", library.top, "library"});
         git(repository.top, {"commit", "-q", "-m", "library"});
         auto submodule = repository.top + "/library";
         Repository::configure(submodule);
         // Git for Windows can convert the line endings of what it clones.
         write(submodule + "/main.cpp", Program);
         git(submodule, {"add", "main.cpp"});

         Repository::writeCompileCommands(repository.workspace, "library/main.cpp");
         repository.expectRefusal("uncommitted-changes", "library/main.cpp (not tracked here", "library/main.cpp");

         Repository::writeCompileCommands(submodule, "main.cpp");
         repository.expectCommit(repository.rename({"--commit"}, "main.cpp", submodule), submodule);
     }},
    {"leaves the change applied and staged when a hook rejects the commit",
     [] {
         Repository repository;
         auto headBefore = repository.head();
         repository.addPreCommitHook("echo no commits today >&2\nexit 1");
         auto result = repository.rename({"--commit", "--json"});
         check(result.exitCode == 3, "the exit code is 3: " + result.output + result.errors);
         auto json = llvm::json::parse(result.output);
         const auto *object = json ? json->getAsObject() : nullptr;
         check(object && object->getString("status") == "success", "the result is a success");
         const auto *warnings = object ? object->getArray("warnings") : nullptr;
         const auto *warning = warnings && warnings->size() == 1 ? (*warnings)[0].getAsObject() : nullptr;
         check(warning && warning->getString("code") == "commit-failed" &&
                   warning->getString("message")->contains("no commits today"),
               "with what git said in a warning: " + result.output);
         check(repository.head() == headBefore, "nothing is committed");
         check(read(repository.workspace + "/main.cpp") == Renamed, "the change is applied");
         check(repository.status() == "M  main.cpp\n?? compile_commands.json\n", "and staged: " + repository.status());

         git(repository.top, {"reset", "-q", "--hard"});
         auto text = repository.rename();
         check(text.exitCode == 3 && llvm::StringRef(text.errors).contains("Warning (commit-failed)"),
               "a text result has the warning too: " + text.errors);
     }},
    {"fails after writing when git has no name for the author",
     [] {
         Repository repository;
         // What overrides every configuration, and git does not accept as a name.
         setEnvironmentVariable("GIT_AUTHOR_NAME", "<>");
         auto result = repository.rename();
         setEnvironmentVariable("GIT_AUTHOR_NAME", "");
         check(result.exitCode == 3 && llvm::StringRef(result.errors).contains("commit-failed"),
               "the exit code is 3: " + result.output + result.errors);
         check(read(repository.workspace + "/main.cpp") == Renamed, "the change is applied");
     }},
    {"runs hooks that print a lot, leave a process running, and change files",
     [] {
         Repository repository;
         repository.addPreCommitHook("i=0\nwhile [ $i -lt 20000 ]; do echo 'a line of the hook'; i=$((i+1)); done\n"
                                     "sleep 5 &\n"
                                     "echo changed > notes.txt");
         repository.expectCommit(repository.rename());
         check(committedFiles(repository.top) == "main.cpp", "what the hook did not stage is not committed");
     }},
    {"commits nothing for a refused refactoring",
     [] {
         Repository repository("",
                               "int twice(int value) { return value * 2; }\nint doubled(int value) { return value; }\n"
                               "int main() { return twice(0) + doubled(0); }\n");
         auto headBefore = repository.head();
         check(repository.rename().exitCode == 1, "it is refused");
         check(repository.head() == headBefore, "nothing is committed");
     }},
};

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        llvm::errs() << "Usage: riktig-cpp-commit-test <riktig-cpp>\n";
        return 2;
    }
    tool = argv[1];
    for (const auto &[name, test] : Tests) {
        currentTest = name;
        test();
    }
    return failures == 0 ? 0 : 1;
}
