#pragma once

#include "Workspace.h"

#include "clang/AST/Decl.h"
#include "clang/Frontend/ASTUnit.h"

#include "llvm/ADT/iterator.h"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace riktig {

struct FileOffset {
    std::string file; // absolute, normalized
    unsigned offset = 0;

    auto operator<=>(const FileOffset &) const = default;
};

// A declaration's identity is the location of its canonical declaration's name, so it survives a re-parse after
// edits that only move text.
// The tag tells apart declarations that share a location (a class template and its class, an implicit constructor
// and its class).
struct DeclIdentity {
    FileOffset location; // empty file for declarations with no source location
    std::string tag;

    auto operator<=>(const DeclIdentity &) const = default;
    [[nodiscard]] std::string describe() const;
};

struct BindingKey {
    FileOffset location;
    std::string role;

    auto operator<=>(const BindingKey &) const = default;
};

using BindingTable = std::map<BindingKey, std::set<DeclIdentity>>;

struct TranslationUnitBindings {
    size_t contextIndex = 0; // in Workspace::contexts()
    std::string mainFile;
    clang::ASTUnit *unit = nullptr;
    BindingTable bindings;
    // Declarations declared or referenced at a token written in a workspace file, outside any macro.
    std::map<FileOffset, std::vector<const clang::NamedDecl *>> namedAtToken;
    // Same, for tokens written in a macro definition or argument.
    std::map<FileOffset, std::vector<const clang::NamedDecl *>> namedAtTokenInMacro;
    std::vector<const clang::NamedDecl *> declarations;
    std::set<std::string> workspaceFiles;
    std::map<std::string, std::vector<std::pair<unsigned, unsigned>>> skippedRanges;
    // For each workspace file, each time that the preprocessor entered it: the ranges that it skipped then.
    std::map<std::string, std::vector<std::vector<std::pair<unsigned, unsigned>>>> inclusions;
    // Macro invocations written in workspace files, including their arguments.
    std::map<std::string, std::vector<std::pair<unsigned, unsigned>>> macroExpansionRanges;
    // Where `_Pragma` operators are written in workspace files, also by a macro written there, and with Microsoft
    // extensions, where any macro is, since one can hide `__pragma`.
    std::map<std::string, std::vector<unsigned>> pragmaOperatorOffsets;
    std::set<std::string> macroNames;
    // Text in workspace files that names symbols the way the linker does: assembler labels, aliases and `asm` code.
    std::map<FileOffset, std::string> linkerTexts;

    // How many times the code at this place of a workspace file is compiled: 0 where conditional compilation skips it,
    // and more than once in a file without an include guard that is included again.
    [[nodiscard]] unsigned timesCompiled(const std::string &file, unsigned offset) const;
};

// The translation units of a parse. The bindings are shared, as the same unit is seen again from other contexts.
class TranslationUnitList {
  public:
    using Storage = std::vector<std::shared_ptr<TranslationUnitBindings>>;

    void add(std::shared_ptr<TranslationUnitBindings> unit) { units_.push_back(std::move(unit)); }
    [[nodiscard]] auto begin() const { return llvm::pointee_iterator<Storage::const_iterator>(units_.begin()); }
    [[nodiscard]] auto end() const { return llvm::pointee_iterator<Storage::const_iterator>(units_.end()); }
    [[nodiscard]] size_t size() const { return units_.size(); }
    TranslationUnitBindings &operator[](size_t index) const { return *units_[index]; }

    // The unit of the same context, in another parse of the workspace.
    [[nodiscard]] const TranslationUnitBindings *counterpartOf(const TranslationUnitBindings &unit) const;
    // Whether the result is to be verified in this unit. Seen from one context, that is the first unit alone.
    [[nodiscard]] bool isVerified(const TranslationUnitBindings &unit) const {
        return !onlyFirstIsVerified || &unit == units_.front().get();
    }

    bool onlyFirstIsVerified = false;

  private:
    Storage units_;
};

DeclIdentity identityOf(const clang::NamedDecl *declaration);
std::string usrOf(const clang::Decl *declaration);
std::optional<FileOffset> fileOffsetOf(const clang::SourceManager &sourceManager, clang::SourceLocation location);

TranslationUnitList collectBindings(const Workspace &workspace, ParsedWorkspace &parsed);

} // namespace riktig
