#pragma once

#include "Protocol.h"
#include "Results.h"
#include "Workspace.h"

#include <string>

namespace riktig {

struct InlineFunctionRequest {
    std::string file; // relative to the workspace root, or absolute
    Position at;
    // Skips the preconditions, for the tests' deliberately naive implementation.
    bool naive = false;
    bool experimental = false; // the caller opts in to a refactoring that is still experimental
};

RefactoringResult inlineFunction(const Workspace &workspace, const InlineFunctionRequest &request);

} // namespace riktig
