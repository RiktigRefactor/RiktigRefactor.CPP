#pragma once

#include "Protocol.h"
#include "Workspace.h"

#include <optional>
#include <string>

namespace riktig {

struct CommentRequest {
    std::string file; // relative to the workspace root, or absolute
    // Exactly one whole comment; whitespace at either end is ignored.
    Position from;
    Position to;
    std::string newText; // for Change Comment
    // Skips the preconditions, for the tests' deliberately naive implementation.
    bool naive = false;
    bool experimental = false; // the caller opts in to a refactoring that is still experimental
};

RefactoringResult changeComment(const Workspace &workspace, const CommentRequest &request);
RefactoringResult removeComment(const Workspace &workspace, const CommentRequest &request);

} // namespace riktig
