#pragma once

// What the case runner and the every-place test share: copying the input of a case into a workspace, building and
// running its program, and applying a refactoring's result.

#include "Protocol.h"
#include "Refactorings.h"

#include "llvm/ADT/StringRef.h"

#include <optional>
#include <string>
#include <vector>

namespace riktig::cases {

inline constexpr const char *DefaultLanguageStandard = "c++20";

struct Failure {
    std::string message;
};

struct Markers {
    std::string file; // relative to the input directory
    unsigned start = 0;
    unsigned end = 0;
    bool found = false;
    // The further location that `/*keep:|*/` gives.
    std::optional<std::string> keepFile;
    unsigned keep = 0;
};

std::string readFile(const std::string &file);
void writeFile(const std::string &file, const std::string &content);
// Relative paths of the regular files under a directory, with `/` separators.
std::vector<std::string> listFiles(const std::string &directory);
bool isSourceFile(llvm::StringRef file);

// Copies the input files, removing the cursor or selection markers.
Markers copyInputWithoutMarkers(const std::string &inputDirectory, const std::string &workspaceDirectory);

// The request that a case makes, with the opt-in to experimental refactorings.
Request requestOf(const std::string &refactoring, const llvm::json::Object &options, const Markers &markers,
                  const std::string &workspaceDirectory);

// One compilation of a source file, with arguments such as `-DWIDE`.
struct CompileEntry {
    std::string file;
    std::vector<std::string> arguments;
};
// The standard is written as in `-std=`. Without entries, each .cpp file is compiled once.
void writeCompileCommands(const std::string &workspaceDirectory, const std::string &languageStandard,
                          const std::vector<CompileEntry> &entries = {});

struct ProgramOutcome {
    bool compiled = false;
    bool passed = false;
    std::string log;
};

enum class Compiler { Clang, Gcc };
bool isGccAvailable();
ProgramOutcome buildAndRun(const std::string &workspaceDirectory, const std::string &languageStandard,
                           Compiler compiler = Compiler::Clang, const std::vector<CompileEntry> &entries = {},
                           const std::vector<std::string> &linkArguments = {});

void applyResult(const RefactoringResult &result, const std::string &workspaceDirectory);
std::string describeRefusal(const RefactoringResult &result);

} // namespace riktig::cases
