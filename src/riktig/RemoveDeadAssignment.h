#pragma once

#include "Protocol.h"
#include "Results.h"
#include "Workspace.h"

#include <string>

namespace riktig {

struct RemoveDeadAssignmentRequest {
    std::string file; // relative to the workspace root, or absolute
    Position at;
    // Skips the preconditions, for the tests' deliberately naive implementation.
    bool naive = false;
};

RefactoringResult removeDeadAssignment(const Workspace &workspace, const RemoveDeadAssignmentRequest &request);

} // namespace riktig
