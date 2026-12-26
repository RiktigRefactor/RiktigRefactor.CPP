#pragma once

#include "Bindings.h"
#include "Protocol.h"
#include "Workspace.h"

#include "llvm/ADT/StringRef.h"

#include <optional>
#include <set>
#include <string>
#include <vector>

namespace riktig {

bool isValidIdentifier(llvm::StringRef name);
// Contains `__` or starts with `_` and an uppercase letter.
bool isReservedIdentifier(llvm::StringRef name);

// Refuses a new name that is not an identifier, is a keyword, is reserved, or is the old name.
std::optional<RefusalReason> validateNewName(const std::string &oldName, const std::string &newName);

// Refuses when one of the names appears in a workspace file where the tool does not know what it refers to: in a
// region that conditional compilation skips, in a directive, in a macro argument, or where no binding was recorded.
std::optional<RefusalReason> checkEveryMentionIsUnderstood(const Workspace &workspace, const TranslationUnitList &units,
                                                           const std::set<std::string> &names,
                                                           const FileOverlay &overlay);

// Refuses when assembler code, an assembler label or an alias attribute in the workspace names one of the names, or a
// mangled symbol made from it: the linker binds those, and no re-parse shows that they changed.
std::optional<RefusalReason> checkNoLinkerTextNames(const Workspace &workspace, const TranslationUnitList &units,
                                                    const std::set<std::string> &names);

// Refuses a variable whose symbol the linker knows by its plain name, when one of the names is also that of a function
// or variable with C linkage, declared in the program or in the C library, which it would replace, or stop replacing.
std::optional<RefusalReason> checkNoSymbolOfOtherCode(const Workspace &workspace, const TranslationUnitList &units,
                                                      const std::vector<const clang::NamedDecl *> &targets,
                                                      const std::set<std::string> &names);

// A string of the workspace that is the symbol by which the linker knows something that is renamed, or would know it by
// its new name.
struct SymbolInString {
    FileOffset location;
    std::string symbol;
    std::string lookedUpBy; // the function that finds a symbol by the string at run time, such as `dlsym`, if any
    bool isOldName = false;
};
std::vector<SymbolInString> symbolsInStrings(const Workspace &workspace, const TranslationUnitList &units,
                                             const std::vector<const clang::NamedDecl *> &targets,
                                             const std::string &oldName, const std::string &newName);

} // namespace riktig
