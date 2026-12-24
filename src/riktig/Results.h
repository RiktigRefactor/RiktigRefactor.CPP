#pragma once

#include "EditMap.h"
#include "Protocol.h"
#include "Workspace.h"

#include <optional>
#include <string>
#include <vector>

namespace riktig {

RefusalReason makeRefusal(const char *code, std::string message, std::optional<FileRange> location = std::nullopt,
                          std::string suggestion = {});
// Every refactoring of this tool is experimental, and runs only when the caller opts in.
RefusalReason experimentalRefusal();
std::optional<FileRange> rangeOf(const Workspace &workspace, const FileOffset &location, unsigned length = 0,
                                 const FileOverlay &overlay = {});
FileOverlay applyEdits(const Workspace &workspace, const EditMap &edits);
std::vector<TextEdit> protocolEdits(const Workspace &workspace, const EditMap &edits);
// The result with these edits, and the warning `comment-lost` for each comment that they delete and write nowhere.
RefactoringResult successWith(const Workspace &workspace, const EditMap &edits);

} // namespace riktig
