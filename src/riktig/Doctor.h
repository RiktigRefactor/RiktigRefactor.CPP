#pragma once

#include "llvm/Support/Error.h"
#include "llvm/Support/JSON.h"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace riktig {

// Everything `doctor` reads from the machine, so that tests can control it.
struct DoctorEnvironment {
    std::string toolVersion;
    std::string operatingSystem;
    std::string runtime;
    std::string currentDirectory;
    std::string homeDirectory;
    std::function<std::optional<std::string>(const std::string &name)> getVariable;
    // Asks the npm registry for the package's dist-tags. The error says why it could not.
    std::function<llvm::Expected<std::map<std::string, std::string>>()> fetchDistTags;
    std::function<bool()> gitIsOnPath;
};

DoctorEnvironment currentDoctorEnvironment();

struct DoctorRefactoring {
    std::string name;
    bool experimental;
};

struct DoctorSection {
    std::string status;
    std::string detail;
};

struct DoctorReport {
    DoctorEnvironment environment;
    DoctorSection newerVersion;
    std::optional<std::string> newerVersionNumber;
    std::optional<std::string> newerVersionTag;
    DoctorSection workspace;
    std::optional<std::string> workspacePath;
    std::optional<std::string> workspaceLoadedWith;
    std::vector<DoctorRefactoring> refactorings;
    DoctorSection git;
    DoctorSection skill;
    std::vector<std::string> skillLocations;

    [[nodiscard]] bool workspaceFailed() const { return workspace.status == "failed"; }
    [[nodiscard]] std::string render() const;
    [[nodiscard]] llvm::json::Value toJson() const;
};

// The command names a refactoring that runs only with --experimental.
bool isExperimentalRefactoring(const std::string &command);

DoctorReport checkDoctor(const std::optional<std::string> &workspace, const DoctorEnvironment &environment);

// The newest of the tags that apply to the installed version that is newer than it, as {tag, version}.
std::optional<std::pair<std::string, std::string>> newerVersionOf(const std::string &installedVersion,
                                                                  const std::map<std::string, std::string> &distTags);

} // namespace riktig
