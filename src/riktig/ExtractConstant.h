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
    std::string name;
    // Skips the preconditions, for the tests' deliberately naive implementation.
    bool naive = false;
};

RefactoringResult extractConstant(const Workspace &workspace, const ExtractConstantRequest &request);

} // namespace riktig
