#pragma once

#include "Bindings.h"

#include "clang/AST/Decl.h"

#include <string>

namespace riktig {

// The declaration that a comment is about: the one directly below it, or else the innermost one around it, or null.
// Declarations inside a function don't count. `place` is in the comment.
const clang::NamedDecl *commentedDeclaration(const TranslationUnitBindings &unit, const FileOffset &place,
                                             const std::string &text);

} // namespace riktig
