#pragma once

#include "Bindings.h"
#include "Locations.h"
#include "Protocol.h"
#include "Refactorings.h"
#include "Workspace.h"

#include <optional>
#include <string>

namespace riktig {

// A request that a refactoring has accepted, with its locations resolved.
struct AcceptedRequest {
    const Refactoring &refactoring;
    std::string file; // absolute
    FoundLocation at;
    std::optional<FileOffset> keep;
    const llvm::json::Object &options;
};

// The suggested commit message of the result, which is a success (the specification's commit-message-generation.md).
CommitMessage commitMessageOf(const Workspace &workspace, const AcceptedRequest &request,
                              const RefactoringResult &result);

} // namespace riktig
