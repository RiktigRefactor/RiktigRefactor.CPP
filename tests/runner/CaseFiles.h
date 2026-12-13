#pragma once

// What the case runner and the every-place test share: copying the input of a case into a workspace, building and
// running its program, and applying a refactoring's result.

#include "Protocol.h"

#include "llvm/ADT/StringRef.h"

#include <string>
#include <vector>

namespace riktig::cases {

struct Failure {
    std::string message;
};

struct Markers {
    std::string file; // relative to the input directory
    unsigned start = 0;
    unsigned end = 0;
    bool found = false;
};

std::string readFile(const std::string &file);
void writeFile(const std::string &file, const std::string &content);
// Relative paths of the regular files under a directory, with `/` separators.
std::vector<std::string> listFiles(const std::string &directory);
bool isSourceFile(llvm::StringRef file);

// Copies the input files, removing the cursor or selection markers.
Markers copyInputWithoutMarkers(const std::string &inputDirectory, const std::string &workspaceDirectory);
void writeCompileCommands(const std::string &workspaceDirectory);

struct ProgramOutcome {
    bool compiled = false;
    bool passed = false;
    std::string log;
};

ProgramOutcome buildAndRun(const std::string &workspaceDirectory);

void applyResult(const RefactoringResult &result, const std::string &workspaceDirectory);
std::string describeRefusal(const RefactoringResult &result);

} // namespace riktig::cases
