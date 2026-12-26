#pragma once

#include "Protocol.h"
#include "Workspace.h"

#include <optional>
#include <string>
#include <vector>

// `--commit` (the specification's commit-message-generation.md, "Committing"): commits the files that a refactoring
// edits, and nothing else. It never amends, pushes or skips hooks.
namespace riktig {

// Why the change must not be applied and committed, or nothing. Then the edited files are tracked and have no changes,
// and neither has any other file of the repository that the check of the change may have read.
std::optional<RefusalReason> refusalBeforeCommitting(const Workspace &workspace,
                                                     const std::vector<std::string> &editedFiles);

// Commits the files, which are absolute paths. Returns what git said when it did not make the commit.
std::optional<std::string> commitFiles(const Workspace &workspace, const std::vector<std::string> &files,
                                       const CommitMessage &message);

} // namespace riktig
