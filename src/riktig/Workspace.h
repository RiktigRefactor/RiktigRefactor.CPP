#pragma once

#include "clang/Frontend/ASTUnit.h"
#include "clang/Tooling/CompilationDatabase.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/FileSystem.h"

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace riktig {

// File contents that replace what is on disk, keyed by absolute path.
using FileOverlay = std::map<std::string, std::string>;

// What parsing a translation unit from the files on disk showed.
struct TranslationUnitFacts {
    std::set<std::string> filesRead; // absolute, normalized, the main file too
    // The names the unit read each file by, by the file's identity on disk, which a symbolic link, a hard link, or
    // another case of the name on a file system that ignores case share.
    std::map<llvm::sys::fs::UniqueID, std::set<std::string>> namesByIdentity;
    // A file read whose identity the tool could not find out.
    std::optional<std::string> fileOfUnknownIdentity;
    bool compiledAsCPlusPlus = true;
};

// The file's identity on disk, such as its device and inode, or nothing when the file cannot be found.
std::optional<llvm::sys::fs::UniqueID> identityOfFile(const std::string &absolutePath);

class Workspace {
  public:
    // Accepts a compile_commands.json file or the directory that holds it.
    static llvm::Expected<Workspace> load(llvm::StringRef compileCommandsPath);

    [[nodiscard]] const std::string &root() const { return root_; }
    [[nodiscard]] const std::vector<std::string> &translationUnits() const { return translationUnits_; }
    [[nodiscard]] const clang::tooling::CompilationDatabase &compilationDatabase() const { return *database_; }
    // The different commands compile_commands.json gives the translation unit; commands that differ only in their
    // output file count as one.
    [[nodiscard]] const std::vector<clang::tooling::CompileCommand> &
    commandsOf(const std::string &translationUnit) const {
        return commands_->at(translationUnit);
    }

    [[nodiscard]] bool contains(llvm::StringRef absolutePath) const;
    // Paths inside the workspace are relative to the root with `/` separators; others stay absolute.
    [[nodiscard]] std::string displayPath(llvm::StringRef absolutePath) const;
    [[nodiscard]] std::string absolutePath(llvm::StringRef pathRelativeToRootOrAbsolute) const;
    llvm::Expected<std::string> read(llvm::StringRef absolutePath, const FileOverlay &overlay = {}) const;

    // The same workspace with only the one translation unit, to analyze the code as that one compiles it.
    [[nodiscard]] Workspace withOnlyTranslationUnit(const std::string &translationUnit) const;
    // What parse() saw of each translation unit it parsed from the files on disk, by translation unit; copies of the
    // workspace share it.
    [[nodiscard]] const std::map<std::string, TranslationUnitFacts> &factsSeenWhenParsed() const { return *facts_; }
    void recordFactsSeenWhenParsed(const std::string &translationUnit, TranslationUnitFacts facts) const {
        (*facts_)[translationUnit] = std::move(facts);
    }

  private:
    std::string root_;
    std::shared_ptr<clang::tooling::CompilationDatabase> database_;
    std::vector<std::string> translationUnits_;
    std::shared_ptr<std::map<std::string, std::vector<clang::tooling::CompileCommand>>> commands_ =
        std::make_shared<std::map<std::string, std::vector<clang::tooling::CompileCommand>>>();
    std::shared_ptr<std::map<std::string, TranslationUnitFacts>> facts_ =
        std::make_shared<std::map<std::string, TranslationUnitFacts>>();
};

struct ParsedWorkspace {
    std::vector<std::unique_ptr<clang::ASTUnit>> units;
    std::vector<std::string> errors;
    bool parsedEveryTranslationUnit = true;
    // Translation units that compile_commands.json gives several different commands, which the tool does not parse.
    std::vector<std::string> translationUnitsWithSeveralCommands;
};

// Why the workspace cannot be refactored when parse() did not parse every translation unit without errors, or
// nothing when it did.
std::optional<std::string> whyWorkspaceDidNotParse(const Workspace &workspace, const ParsedWorkspace &parsed);

ParsedWorkspace parse(const Workspace &workspace, const FileOverlay &overlay);

std::string normalizedAbsolutePath(llvm::StringRef path, llvm::StringRef baseDirectory);

} // namespace riktig
