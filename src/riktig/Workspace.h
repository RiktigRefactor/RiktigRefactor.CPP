#pragma once

#include "clang/Frontend/ASTUnit.h"
#include "clang/Tooling/CompilationDatabase.h"
#include "llvm/Support/Error.h"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace riktig {

// File contents that replace what is on disk, keyed by absolute path.
using FileOverlay = std::map<std::string, std::string>;

// What parsing a translation unit from the files on disk showed.
struct TranslationUnitFacts {
    std::set<std::string> filesRead; // absolute, normalized, the main file too
    bool compiledAsCPlusPlus = true;
};

class Workspace {
  public:
    // Accepts a compile_commands.json file or the directory that holds it.
    static llvm::Expected<Workspace> load(llvm::StringRef compileCommandsPath);

    [[nodiscard]] const std::string &root() const { return root_; }
    [[nodiscard]] const std::vector<std::string> &translationUnits() const { return translationUnits_; }
    [[nodiscard]] const clang::tooling::CompilationDatabase &compilationDatabase() const { return *database_; }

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
    std::shared_ptr<std::map<std::string, TranslationUnitFacts>> facts_ =
        std::make_shared<std::map<std::string, TranslationUnitFacts>>();
};

struct ParsedWorkspace {
    std::vector<std::unique_ptr<clang::ASTUnit>> units;
    std::vector<std::string> errors;
    bool parsedEveryTranslationUnit = true;
};

ParsedWorkspace parse(const Workspace &workspace, const FileOverlay &overlay);

std::string normalizedAbsolutePath(llvm::StringRef path, llvm::StringRef baseDirectory);

} // namespace riktig
