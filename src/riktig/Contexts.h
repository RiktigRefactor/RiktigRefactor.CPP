#pragma once

#include "Bindings.h"
#include "Protocol.h"
#include "Workspace.h"

#include <functional>
#include <vector>

// A header, or a source file with several entries in compile_commands.json, is compiled in several contexts, and the
// same text can mean something else in each: other types, overloads, constants or macros.
namespace riktig {

// Runs the refactoring as seen from every context that compiles a file that it edits or that `requested` names, and
// refuses unless each of them accepts it with the same edits. So a refactoring may decide from the first translation
// unit that compiles the code.
RefactoringResult runInEveryContext(const Workspace &workspace, const std::vector<FileOffset> &requested,
                                    const std::function<RefactoringResult(const Workspace &)> &refactor);

// For Rename, which looks at every declaration and reference of every translation unit at once. It has only the checks
// of the edited files in common with the others: that none is generated, or also read under another name.
RefactoringResult runOnce(const Workspace &workspace,
                          const std::function<RefactoringResult(const Workspace &)> &refactor);

} // namespace riktig
