#pragma once

#include "Locations.h"
#include "Protocol.h"
#include "Workspace.h"

#include "llvm/Support/Error.h"
#include "llvm/Support/JSON.h"

#include <optional>
#include <string>
#include <vector>

namespace riktig {

// `LongText` can be empty, and the command line reads it from stdin for `-`.
enum class OptionType { Text, LongText, Names, Location };

struct Option {
    std::string name; // in a request's `options`
    std::string flag; // on the command line
    OptionType type = OptionType::Text;
    bool required = false;
    std::string description;
};

struct Refactoring {
    std::string name;
    std::string title;
    LocationKind location = LocationKind::Cursor;
    std::vector<Option> options;
    std::string summary;
    std::string useWhen;
    std::string covers; // what the location must cover
    std::string preconditions;
    std::vector<std::string> commonRefusals;
};

// Every refactoring of the tool, in the order of the usage text. All of them are experimental.
const std::vector<Refactoring> &allRefactorings();
const Refactoring *findRefactoring(llvm::StringRef name);

// Whether the refactoring takes `allowCallerInfoChanges`.
bool takesCallerInfoOption(const Refactoring &refactoring);

// A request of the protocol.
struct Request {
    std::string refactoring;
    std::string workspace;
    RequestedLocation location;
    llvm::json::Object options;
    // Working out the message can take as long as checking the change again.
    bool withCommitMessage = false;
};

struct Outcome {
    RefactoringResult result;
    std::optional<Workspace> workspace; // absent when the request was refused before loading one
};

// Carries out a request: the one way in for the command line and the MCP server. It refuses without
// `options.experimental`, and writes nothing. The error says what is wrong with a request that can't be carried out.
llvm::Expected<Outcome> runRequest(const Request &request);

struct EditedFile {
    std::string displayPath;
    std::string path;
    std::string before;
    std::string after;
};

llvm::Expected<std::vector<EditedFile>> editedFiles(const Workspace &workspace, const std::vector<TextEdit> &edits);

// Writes nothing unless every file can be written and is in the workspace, also after following symbolic links.
llvm::Error writeFiles(const Workspace &workspace, const std::vector<EditedFile> &files);

} // namespace riktig
