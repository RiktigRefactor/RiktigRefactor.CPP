#pragma once

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

namespace riktig {

// Writes the difference between the two texts of a file as a unified diff, with three lines of context.
void printUnifiedDiff(llvm::raw_ostream &out, llvm::StringRef path, llvm::StringRef before, llvm::StringRef after);

} // namespace riktig
