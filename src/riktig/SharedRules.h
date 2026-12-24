#pragma once

#include "Bindings.h"
#include "Protocol.h"
#include "Workspace.h"

#include "clang/AST/ASTTypeTraits.h"
#include "clang/AST/Decl.h"

#include <optional>
#include <set>
#include <string>
#include <vector>

// Rules that correctness-and-refusal-principles.md gives for every refactoring.
namespace riktig {

// Names that the language, the standard library or a common framework looks up without the program spelling them
// at the place of use: entry points, the range and tuple protocols, coroutine promises, and customization points
// found by argument-dependent lookup.
const std::set<std::string> &namesWithARoleByConvention();

// Whether a declaration of the same kind with this name would have a role by convention: a function with one of the
// names above, or a type that is a member with a name that the standard library's traits look up, such as `value_type`.
bool hasRoleByConvention(const clang::NamedDecl *declaration, const std::string &name);

// For a refactoring that gives a function another signature or container, or deletes it. Refuses when the function has
// a role by convention, when its body has code that conditional compilation skips, and when its body reads its own
// signature, as `__PRETTY_FUNCTION__` and `std::source_location` do, or, when `movesToAnotherFile`, its file.
std::optional<RefusalReason> checkFunctionCanChange(const Workspace &workspace,
                                                    const std::vector<TranslationUnitBindings> &units,
                                                    const std::vector<const clang::NamedDecl *> &declarations,
                                                    bool movesToAnotherFile = false);

// Whether the body of the function around the statement has a preprocessor directive, so that the statement can have
// something else around it in another configuration.
bool functionAroundHasDirective(clang::ASTContext &context, const clang::DynTypedNode &statement,
                                const std::string &fileText);

} // namespace riktig
