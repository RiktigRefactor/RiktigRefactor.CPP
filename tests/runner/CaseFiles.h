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
// The arguments that compile the files of a case: `compileArguments` in its case.json, such as `["-std=c++14"]` or
// `["-x", "c", "-std=c17"]`, or else `-std=c++20`.
std::vector<std::string> compileArgumentsOf(const std::string &caseDirectory);
// Creates the links that case.json asks for: `symbolicLinks` and `hardLinks` each map the path of a link to what it
// links to, such as `{"include": "src"}`. A symbolic link's target is relative to the link's directory, as `ln -s`
// takes it; a hard link's is relative to the workspace.
void createLinks(const std::string &caseDirectory, const std::string &workspaceDirectory);
void writeCompileCommands(const std::string &workspaceDirectory, const std::vector<std::string> &compileArguments);

struct ProgramOutcome {
    bool compiled = false;
    bool passed = false;
    std::string log;
};

ProgramOutcome buildAndRun(const std::string &workspaceDirectory, const std::vector<std::string> &compileArguments);

void applyResult(const RefactoringResult &result, const std::string &workspaceDirectory);
std::string describeRefusal(const RefactoringResult &result);

} // namespace riktig::cases
