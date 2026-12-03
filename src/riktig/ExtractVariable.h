#pragma once

#include "Protocol.h"
#include "Results.h"
#include "Workspace.h"

#include <string>

namespace riktig {

struct ExtractVariableRequest {
    std::string file; // relative to the workspace root, or absolute
    Position from;
    Position to; // exclusive
    std::string newName;
    // Skips the preconditions, for the tests' deliberately naive implementation.
    bool naive = false;
};

RefactoringResult extractVariable(const Workspace &workspace, const ExtractVariableRequest &request);

} // namespace riktig
