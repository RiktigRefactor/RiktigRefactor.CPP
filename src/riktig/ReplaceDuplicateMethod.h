#pragma once

#include "Protocol.h"
#include "Results.h"
#include "Workspace.h"

#include <string>

namespace riktig {

struct ReplaceDuplicateMethodRequest {
    std::string file; // the duplicate, which is deleted: relative to the workspace root, or absolute
    Position at;
    std::string keepFile; // the function to keep
    Position keepAt;
    // Skips the preconditions, for the tests' deliberately naive implementation.
    bool naive = false;
    bool experimental = false; // the caller opts in to a refactoring that is still experimental
};

RefactoringResult replaceDuplicateMethod(const Workspace &workspace, const ReplaceDuplicateMethodRequest &request);

} // namespace riktig
