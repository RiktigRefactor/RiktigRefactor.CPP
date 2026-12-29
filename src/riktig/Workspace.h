#pragma once

#include "clang/Frontend/ASTUnit.h"
#include "clang/Tooling/CompilationDatabase.h"
#include "llvm/Support/Error.h"

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace riktig {

struct TranslationUnitBindings;

// File contents that replace what is on disk, keyed by absolute path.
using FileOverlay = std::map<std::string, std::string>;

// One way that the workspace compiles a file: an entry of compile_commands.json. A file with several entries, such as
// one compiled again with another `-D`, is compiled in several contexts.
struct CompilationContext {
    std::string file; // absolute, normalized
    clang::tooling::CompileCommand command;
};

struct ParsedUnit {
    size_t contextIndex = 0; // in Workspace::contexts()
    std::shared_ptr<clang::ASTUnit> ast;
    std::vector<std::string> errors;
    std::shared_ptr<TranslationUnitBindings> bindings; // filled by collectBindings
};

struct ParsedWorkspace {
    std::vector<std::shared_ptr<ParsedUnit>> units;
    std::vector<std::string> errors;
    bool parsedEveryTranslationUnit = true;
    bool onlyFirstIsVerified = false;
};

class Workspace {
  public:
    // Accepts a compile_commands.json file or the directory that holds it.
    static llvm::Expected<Workspace> load(llvm::StringRef compileCommandsPath);

    [[nodiscard]] const std::string &root() const { return root_; }
    [[nodiscard]] const std::vector<CompilationContext> &contexts() const { return *contexts_; }

    // The same workspace, seen from one of its contexts: that one comes first when it is parsed, so what a refactoring
    // finds out about code that several contexts compile is what holds in that one. Only it is verified after the
    // edits, so a caller must look from every context that compiles an edited file (see Contexts.h).
    [[nodiscard]] Workspace seenFrom(size_t contextIndex) const;

    [[nodiscard]] bool contains(llvm::StringRef absolutePath) const;
    // Paths inside the workspace are relative to the root with `/` separators; others stay absolute.
    [[nodiscard]] std::string displayPath(llvm::StringRef absolutePath) const;
    [[nodiscard]] std::string absolutePath(llvm::StringRef pathRelativeToRootOrAbsolute) const;
    llvm::Expected<std::string> read(llvm::StringRef absolutePath, const FileOverlay &overlay = {}) const;

    // The text of each file of the workspace as it was when first parsed from disk, so that a file that has changed
    // since is not written over.
    [[nodiscard]] std::optional<std::string> analyzedText(llvm::StringRef absolutePath) const;
    void recordAnalyzedText(const std::string &absolutePath, llvm::StringRef text) const;

    // The files that the translation units read, headers of libraries too, as absolute paths.
    [[nodiscard]] const std::set<std::string> &filesRead() const { return *filesRead_; }
    void recordFileRead(const std::string &absolutePath) const { filesRead_->insert(absolutePath); }

    // Frees the syntax trees that `parse` keeps, so that a refactoring that is seen from several contexts parses once.
    void forgetParses() const;

  private:
    friend ParsedWorkspace parse(const Workspace &workspace, const FileOverlay &overlay);

    struct Parse {
        FileOverlay overlay;
        std::vector<std::shared_ptr<ParsedUnit>> units; // in the order of the contexts
    };

    std::string root_;
    std::shared_ptr<const std::vector<CompilationContext>> contexts_;
    std::optional<size_t> seenFrom_;
    std::shared_ptr<FileOverlay> analyzed_ = std::make_shared<FileOverlay>();
    std::shared_ptr<std::set<std::string>> filesRead_ = std::make_shared<std::set<std::string>>();
    std::shared_ptr<std::vector<Parse>> parses_ = std::make_shared<std::vector<Parse>>();
};

// Parses every context. With an overlay, a translation unit that reads none of its files is not parsed again.
ParsedWorkspace parse(const Workspace &workspace, const FileOverlay &overlay);

// A hash of the tokens that the compiler gets from the preprocessor in one context, with the text that macros make of
// their arguments, but without line numbers, dates and times. Nothing when the preprocessor gives up.
std::optional<std::string> hashOfPreprocessedTokens(const Workspace &workspace, size_t contextIndex,
                                                    const FileOverlay &overlay);

std::string normalizedAbsolutePath(llvm::StringRef path, llvm::StringRef baseDirectory);

} // namespace riktig
