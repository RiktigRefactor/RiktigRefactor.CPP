#pragma once

#include "llvm/ADT/StringRef.h"

#include <optional>
#include <string>
#include <vector>

// The comments that something besides people reads. docs/change-comment.md lists them for users, with a source for
// each, and a test compares it with these.
namespace riktig {

// What reads the comment without changing the program, such as `a linter`, or nothing. The mark can be anywhere in the
// comment, as in `// why // NOLINT`.
std::optional<std::string> toolThatReads(llvm::StringRef comment);

std::vector<std::string> toolsThatReadComments();

// Which program makes code of the comment that goes into the program, or nothing.
std::optional<std::string> codeGeneratorThatReads(llvm::StringRef comment, llvm::StringRef fileText);

} // namespace riktig
