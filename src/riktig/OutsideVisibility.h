#pragma once

#include "Bindings.h"
#include "Protocol.h"
#include "Workspace.h"

#include <string>
#include <vector>

namespace riktig {

// The warning `visible-outside-workspace` for each of the declarations that code outside the workspace could use: it is
// declared in a header, has external linkage or can be named without linkage, and is not private.
// `consequence` says what such code would see, as in "would still use the old name".
std::vector<Warning> warningsForOutsideUsers(const Workspace &workspace,
                                             const std::vector<TranslationUnitBindings> &units,
                                             const std::vector<const clang::NamedDecl *> &declarations,
                                             const std::string &consequence);

} // namespace riktig
