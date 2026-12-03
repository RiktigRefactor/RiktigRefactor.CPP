#pragma once

#include "Protocol.h"
#include "Results.h"
#include "Workspace.h"

#include <string>

namespace riktig {

struct ReplaceDuplicateMethodRequest {
    std::string file; // the function to keep: relative to the workspace root, or absolute
    Position at;
    std::string duplicateFile; // the function to remove
    Position duplicateAt;
    // Skips the preconditions, for the tests' deliberately naive implementation.
    bool naive = false;
};

RefactoringResult replaceDuplicateMethod(const Workspace &workspace, const ReplaceDuplicateMethodRequest &request);

} // namespace riktig
