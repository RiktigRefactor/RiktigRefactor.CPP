#pragma once

#include "Protocol.h"
#include "Results.h"
#include "Workspace.h"

#include <string>

namespace riktig {

struct ExtractConstantRequest {
    std::string file; // relative to the workspace root, or absolute
    Position from;
    Position to; // exclusive
    std::string newName;
    // Skips the preconditions, for the tests' deliberately naive implementation.
    bool naive = false;
    bool experimental = false; // the caller opts in to a refactoring that is still experimental
};

RefactoringResult extractConstant(const Workspace &workspace, const ExtractConstantRequest &request);

} // namespace riktig
