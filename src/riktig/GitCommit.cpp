#include "GitCommit.h"

#include "RefusalCodes.h"
#include "Results.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/FileUtilities.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"

#include <map>

namespace riktig {

namespace codes = refusal_codes;
namespace fs = llvm::sys::fs;
namespace path = llvm::sys::path;

namespace {

struct GitOutput {
    bool succeeded = false;
    std::string text; // on failure, everything that git printed
};

// A temporary file that is deleted with this object.
struct TemporaryFile {
    TemporaryFile() : error(fs::createTemporaryFile("riktig-cpp", "tmp", name)), remover(name) {}

    [[nodiscard]] std::string read() const {
        auto buffer = llvm::MemoryBuffer::getFile(name);
        return buffer ? (*buffer)->getBuffer().str() : "";
    }

    // Whether all of the text was written.
    [[nodiscard]] bool write(llvm::StringRef text) {
        if (error) {
            return false;
        }
        llvm::raw_fd_ostream out(name, error);
        if (!error) {
            out << text;
            out.close();
            error = out.error();
        }
        return !error;
    }

    llvm::SmallString<128> name;
    std::error_code error;
    llvm::FileRemover remover;
};

GitOutput git(llvm::StringRef directory, const std::vector<std::string> &arguments) {
    auto program = llvm::sys::findProgramByName("git");
    if (!program) {
        return {.succeeded = false, .text = "git is not on the path"};
    }
    // Into files, not pipes: a process that a hook leaves running would keep a pipe open.
    TemporaryFile output;
    TemporaryFile errors;
    if (output.error || errors.error) {
        return {.succeeded = false, .text = "a temporary file can't be created"};
    }
    std::vector<llvm::StringRef> command{"git", "-C", directory};
    command.insert(command.end(), arguments.begin(), arguments.end());
    // The input is empty, as nobody is there to answer a question.
    std::optional<llvm::StringRef> redirects[] = {llvm::StringRef(), output.name.str(), errors.name.str()};
    std::string problem;
    int status = llvm::sys::ExecuteAndWait(*program, command, std::nullopt, redirects, 0, 0, &problem);
    if (status == 0) {
        return {.succeeded = true, .text = output.read()};
    }
    return {.succeeded = false, .text = llvm::StringRef(output.read() + errors.read() + problem).trim().str()};
}

// The entries of output that `-z` separates with null characters.
std::vector<std::string> entriesOf(llvm::StringRef output) {
    llvm::SmallVector<llvm::StringRef> parts;
    output.split(parts, '\0', -1, /*KeepEmpty=*/false);
    std::vector<std::string> entries;
    entries.reserve(parts.size());
    for (auto part : parts) {
        entries.push_back(part.str());
    }
    return entries;
}

std::string realPathOf(const llvm::Twine &file) {
    llvm::SmallString<256> real;
    if (fs::real_path(file, real)) {
        file.toVector(real);
    }
    path::native(real, path::Style::posix);
    return std::string(real);
}

std::string below(const std::string &directory, llvm::StringRef name) { return directory + "/" + name.str(); }

// Where git's work tree starts, or what git says when there is none.
struct WorkTree {
    std::optional<std::string> top;
    std::string problem;
};

WorkTree workTreeAround(const std::string &directory) {
    auto location = git(directory, {"rev-parse", "--is-inside-work-tree", "--show-cdup"});
    llvm::SmallVector<llvm::StringRef> lines;
    llvm::StringRef(location.text).split(lines, '\n');
    if (!location.succeeded || lines.size() < 2 || lines[0].trim() != "true") {
        return {.top = std::nullopt, .problem = location.succeeded ? "" : " git says: " + location.text};
    }
    // `../` for each directory up to the top.
    llvm::SmallString<256> top(realPathOf(directory));
    for (auto up = lines[1].trim(); up.consume_front("../");) {
        path::remove_filename(top, path::Style::posix);
    }
    return {.top = std::string(top), .problem = ""};
}

// The work tree around the workspace. A build directory beside the repository puts the root of the workspace above
// both, and then it is the one around the files to edit.
WorkTree workTreeOf(const Workspace &workspace, const std::vector<std::string> &files) {
    auto tree = workTreeAround(workspace.root());
    if (!tree.top && !files.empty()) {
        auto around = workTreeAround(path::parent_path(files.front()).str());
        return around.top ? around : tree;
    }
    return tree;
}

// The name by which git knows the file, or its whole path when it is not below the top.
std::string nameInTree(const std::string &top, const std::string &file) {
    auto real = realPathOf(file);
    llvm::StringRef name = real;
    return name.consume_front(top) && name.consume_front("/") ? name.str() : real;
}

struct Change {
    std::string state; // the two letters of `git status`, or words
    std::string file;  // relative to the top

    [[nodiscard]] bool isUntracked() const { return state == "??"; }
    [[nodiscard]] std::string describe() const { return state + " " + file; }
};

RefusalReason uncommitted(const std::string &what, const std::vector<std::string> &files) {
    return makeRefusal(codes::UncommittedChanges, what + ":\n" + llvm::join(files, "\n"), std::nullopt,
                       "Commit or stash those changes first.");
}

bool isSourceOrBuildFile(llvm::StringRef file) {
    static const llvm::StringSet<> names{
        "cmakelists.txt",
        "cmakepresets.json",
        "cmakeuserpresets.json",
        "makefile",
        "gnumakefile",
        "meson.build",
        "meson.options",
        "meson_options.txt",
        "build",
        "build.bazel",
        "workspace",
        "workspace.bazel",
        "module.bazel",
        "buck",
        "configure",
        "configure.ac",
        "configure.in",
        "sconstruct",
        "sconscript",
        "wscript",
        "xmake.lua",
        "premake5.lua",
        "conanfile.txt",
        "conanfile.py",
        "vcpkg.json",
        "build.ninja",
        "compile_flags.txt",
        "compile_commands.json",
        "vcpkg-configuration.json",
    };
    static const llvm::StringSet<> extensions{
        ".c",   ".cc",  ".cp",    ".cpp",     ".cxx", ".c++",   ".h",       ".hh",   ".hpp", ".hxx",  ".h++",
        ".inl", ".ipp", ".tpp",   ".tcc",     ".txx", ".inc",   ".ixx",     ".cppm", ".ccm", ".cxxm", ".m",
        ".mm",  ".cu",  ".s",     ".asm",     ".def", ".ld",    ".l",       ".ll",   ".y",   ".yy",   ".proto",
        ".idl", ".in",  ".am",    ".mk",      ".mak", ".cmake", ".bzl",     ".gn",   ".gni", ".gyp",  ".gypi",
        ".pro", ".pri", ".props", ".targets", ".sln", ".slnx",  ".vcxproj",
    };
    auto name = path::filename(file, path::Style::posix).lower();
    return names.contains(name) || extensions.contains(path::extension(name, path::Style::posix));
}

// Whether the file is in a directory that a build has made, which has nothing that was not made from other files.
bool isBuildOutput(const std::string &top, llvm::StringRef file) {
    llvm::SmallVector<llvm::StringRef> parts;
    file.split(parts, '/');
    std::string directory = top;
    for (auto part : llvm::ArrayRef(parts).drop_back()) {
        directory = below(directory, part);
        // CMake can also build among the sources.
        bool isBuildDirectory =
            fs::exists(below(directory, "CMakeCache.txt")) && !fs::exists(below(directory, "CMakeLists.txt"));
        if (part == "CMakeFiles" || isBuildDirectory || fs::exists(below(directory, "meson-private"))) {
            return true;
        }
    }
    return false;
}

// Tells whether a changed file of the repository may be one that the tool or a build of the workspace reads.
class FileTeller {
  public:
    FileTeller(const Workspace &workspace, std::string top) : workspace_(workspace), top_(std::move(top)) {}

    [[nodiscard]] bool mayBeRead(const Change &change) {
        if (change.isUntracked() &&
            // It describes the build, and is usually made by it and not committed.
            (path::filename(change.file, path::Style::posix) == "compile_commands.json" ||
             isBuildOutput(top_, change.file))) {
            return false;
        }
        auto onDisk = realPathOf(below(top_, change.file));
        if (fs::is_directory(onDisk)) {
            // A submodule, another repository, or a link to a directory.
            auto prefix = llvm::StringRef(onDisk).rtrim('/').str() + "/";
            return llvm::any_of(filesRead(), [&](const auto &file) { return file.getKey().starts_with(prefix); });
        }
        return isSourceOrBuildFile(change.file) || filesRead().contains(onDisk);
    }

  private:
    const llvm::StringSet<> &filesRead() {
        if (!filesRead_) {
            filesRead_.emplace();
            for (const auto &file : workspace_.filesRead()) {
                filesRead_->insert(realPathOf(file));
            }
        }
        return *filesRead_;
    }

    const Workspace &workspace_;
    std::string top_;
    std::optional<llvm::StringSet<>> filesRead_;
};

} // namespace

std::optional<RefusalReason> refusalBeforeCommitting(const Workspace &workspace,
                                                     const std::vector<std::string> &editedFiles) {
    auto tree = workTreeOf(workspace, editedFiles);
    if (!tree.top) {
        return makeRefusal(codes::NotAGitRepository, "`" + workspace.root() +
                                                         "` is not in a git work tree, so `--commit` can't commit." +
                                                         tree.problem);
    }
    const std::string &top = *tree.top;
    auto status =
        git(top, {"status", "--porcelain", "-z", "--no-renames", "--untracked-files=all", "--ignore-submodules=none"});
    auto index = git(top, {"ls-files", "-v", "-z"});
    // Without these, nothing shows that the files are committed.
    for (const auto &output : {status, index}) {
        if (!output.succeeded) {
            return uncommitted("git failed", {output.text});
        }
    }
    for (llvm::StringRef operation : {"merge", "cherry-pick", "revert"}) {
        auto head = operation.upper() + "_HEAD";
        llvm::replace(head, '-', '_');
        if (git(top, {"rev-parse", "--quiet", "--verify", head}).succeeded) {
            return makeRefusal(
                codes::UncommittedChanges,
                ("A " + operation + " is in progress, so a commit of some files would not be the refactoring alone.")
                    .str(),
                std::nullopt, ("Finish or abort the " + operation + " first.").str());
        }
    }

    std::map<std::string, Change> changes;
    std::vector<std::string> unmerged;
    for (const auto &entry : entriesOf(status.text)) {
        Change change{.state = entry.substr(0, 2), .file = entry.substr(3)};
        if (llvm::StringRef(change.state).contains('U') || change.state == "AA" || change.state == "DD") {
            unmerged.push_back(change.describe());
        }
        changes[change.file] = std::move(change);
    }
    if (!unmerged.empty()) {
        return uncommitted("Files have merge conflicts", unmerged);
    }

    // `H` is a file that git compares with the disk; other tags hide changes, and an untracked file has none.
    std::map<std::string, char> tags;
    for (const auto &entry : entriesOf(index.text)) {
        tags[entry.substr(2)] = entry[0];
    }
    std::vector<std::string> notCommitted;
    for (const auto &file : editedFiles) {
        auto name = nameInTree(top, file);
        auto tag = tags.find(name);
        if (auto change = changes.find(name); change != changes.end()) {
            notCommitted.push_back(change->second.describe());
        } else if (tag == tags.end() || tag->second != 'H') {
            notCommitted.push_back(name + " (not tracked here, or git is told to overlook its changes)");
        }
    }
    if (!notCommitted.empty()) {
        return uncommitted("A file that the refactoring would edit is not committed as it is on disk", notCommitted);
    }

    for (const auto &[file, tag] : tags) {
        // A sparse checkout leaves out files that it skips.
        if (llvm::isLower(tag) || (tag == 'S' && fs::exists(below(top, file)))) {
            changes[file] = {.state = "(overlooked by git)", .file = file};
        }
    }
    FileTeller teller(workspace, top);
    std::vector<std::string> others;
    for (const auto &[file, change] : changes) {
        if (teller.mayBeRead(change)) {
            others.push_back(change.describe());
        }
    }
    if (!others.empty()) {
        return uncommitted("Other files that the workspace is built from are not committed, and the check of the "
                           "change relied on them",
                           others);
    }
    return std::nullopt;
}

std::optional<std::string> commitFiles(const Workspace &workspace, const std::vector<std::string> &files,
                                       const CommitMessage &message) {
    // Without paths, git would commit whatever is staged.
    if (files.empty()) {
        return std::nullopt;
    }
    auto tree = workTreeOf(workspace, files);
    if (!tree.top) {
        return "not in a git work tree." + tree.problem;
    }
    // Each file as it is named: `[1].cpp` is not a pattern.
    std::string paths;
    for (const auto &file : files) {
        paths += ":(literal)" + nameInTree(*tree.top, file) + '\0';
    }
    // In files, because a command line has a limited length.
    TemporaryFile messageFile;
    TemporaryFile pathsFile;
    if (!messageFile.write(message.text()) || !pathsFile.write(paths)) {
        return "a temporary file can't be written";
    }
    auto pathsOption = "--pathspec-from-file=" + pathsFile.name.str().str();
    auto messageOption = "--file=" + messageFile.name.str().str();
    for (const auto &command : {
             std::vector<std::string>{"add", "--update", pathsOption, "--pathspec-file-nul"},
             std::vector<std::string>{"commit", messageOption, pathsOption, "--pathspec-file-nul"},
         }) {
        if (auto done = git(*tree.top, command); !done.succeeded) {
            return done.text;
        }
    }
    return std::nullopt;
}

} // namespace riktig
