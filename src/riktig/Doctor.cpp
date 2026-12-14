#include "Doctor.h"

#include "ReportIssue.h"
#include "Workspace.h"

#include "llvm/Support/FileSystem.h"
#include "llvm/Support/FileUtilities.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"

#include <algorithm>
#include <cstdlib>
#include <regex>

namespace riktig {

namespace {

const char *const skipped = "skipped";

// The refactoring commands, in the order of the usage text. Each is experimental until it meets the specification's
// "Experimental refactorings", and runs only with --experimental.
const std::vector<DoctorRefactoring> supportedRefactorings = {
    {.name = "rename", .experimental = true},
    {.name = "extract-iife", .experimental = true},
    {.name = "extract-method", .experimental = true},
    {.name = "make-method-static", .experimental = true},
    {.name = "move-static-member", .experimental = true},
    {.name = "convert-to-instance-method", .experimental = true},
    {.name = "extract-object-from-arguments", .experimental = true},
    {.name = "return-from-each-branch", .experimental = true},
    {.name = "extract-variable", .experimental = true},
    {.name = "extract-constant", .experimental = true},
    {.name = "replace-parameter-with-value", .experimental = true},
    {.name = "inline-function", .experimental = true},
    {.name = "replace-duplicate-method", .experimental = true},
    {.name = "remove-dead-assignment", .experimental = true},
    {.name = "inline-variable", .experimental = true},
    {.name = "remove-unused-include", .experimental = true},
    {.name = "introduce-guard-clause", .experimental = true},
    {.name = "unroll-loop", .experimental = true},
};

struct ParsedVersion {
    int major;
    int minor;
    int patch;
    bool isPrerelease;
    int prereleaseNumber;
};

std::optional<ParsedVersion> parseVersion(const std::string &text) {
    static const std::regex pattern(R"(^(\d+)\.(\d+)\.(\d+)(?:-main\.(\d+))?$)");
    std::smatch match;
    if (!std::regex_match(text, match, pattern)) {
        return std::nullopt;
    }
    return ParsedVersion{
        .major = std::stoi(match[1]),
        .minor = std::stoi(match[2]),
        .patch = std::stoi(match[3]),
        .isPrerelease = match[4].matched,
        .prereleaseNumber = match[4].matched ? std::stoi(match[4]) : 0,
    };
}

bool isNewer(const std::string &candidateText, const std::string &installedText) {
    auto candidate = parseVersion(candidateText);
    auto installed = parseVersion(installedText);
    if (!candidate || !installed) {
        return false;
    }
    if (candidate->major != installed->major) {
        return candidate->major > installed->major;
    }
    if (candidate->minor != installed->minor) {
        return candidate->minor > installed->minor;
    }
    if (candidate->patch != installed->patch) {
        return candidate->patch > installed->patch;
    }
    if (candidate->isPrerelease != installed->isPrerelease) {
        return installed->isPrerelease;
    }
    return candidate->prereleaseNumber > installed->prereleaseNumber;
}

std::optional<std::string> reasonToSkipNewerVersionCheck(const DoctorEnvironment &environment) {
    for (const char *name : {"CI", "NO_UPDATE_NOTIFIER", "RIKTIG_NO_UPDATE_CHECK"}) {
        auto value = environment.getVariable(name);
        if (value && !value->empty()) {
            return std::string(name) + " is set";
        }
    }
    if (environment.toolVersion == "0.0.0") {
        return "this is a build from source (version 0.0.0)";
    }
    return std::nullopt;
}

llvm::Expected<std::map<std::string, std::string>> fetchDistTagsWithCurl(const std::string &registry) {
    auto curl = llvm::sys::findProgramByName("curl");
    if (!curl) {
        return llvm::createStringError(std::errc::no_such_file_or_directory, "curl is not on the path");
    }
    std::string base = registry;
    while (!base.empty() && base.back() == '/') {
        base.pop_back();
    }
    std::string url = base + "/-/package/" + ToolName + "/dist-tags";
    llvm::SmallString<128> outputPath;
    llvm::SmallString<128> errorPath;
    if (auto error = llvm::sys::fs::createTemporaryFile("riktig-doctor", "out", outputPath)) {
        return llvm::createStringError(error, "cannot create a temporary file");
    }
    llvm::FileRemover removeOutput(outputPath);
    if (auto error = llvm::sys::fs::createTemporaryFile("riktig-doctor", "err", errorPath)) {
        return llvm::createStringError(error, "cannot create a temporary file");
    }
    llvm::FileRemover removeError(errorPath);
    std::vector<llvm::StringRef> arguments = {*curl, "--silent", "--show-error", "--fail", "--max-time", "10", url};
    std::optional<llvm::StringRef> redirects[] = {
        std::nullopt,
        llvm::StringRef(outputPath),
        llvm::StringRef(errorPath),
    };
    int exitCode = llvm::sys::ExecuteAndWait(*curl, arguments, std::nullopt, redirects);
    if (exitCode != 0) {
        std::string message = "registry could not be reached";
        if (auto errorText = llvm::MemoryBuffer::getFile(errorPath)) {
            auto text = llvm::StringRef((*errorText)->getBuffer()).trim();
            if (!text.empty()) {
                message = text.str();
            }
        }
        return llvm::createStringError(std::errc::io_error, "%s", message.c_str());
    }
    auto body = llvm::MemoryBuffer::getFile(outputPath);
    if (!body) {
        return llvm::createStringError(body.getError(), "cannot read the registry's answer");
    }
    auto parsed = llvm::json::parse((*body)->getBuffer());
    if (!parsed) {
        return parsed.takeError();
    }
    auto *object = parsed->getAsObject();
    if (object == nullptr) {
        return llvm::createStringError(std::errc::bad_message, "registry answered no dist-tags");
    }
    std::map<std::string, std::string> tags;
    for (const auto &[tag, version] : *object) {
        if (auto text = version.getAsString()) {
            tags[tag.str()] = text->str();
        }
    }
    return tags;
}

std::optional<std::string> variableFromProcess(const std::string &name) {
    const char *value = std::getenv(name.c_str());
    if (value == nullptr) {
        return std::nullopt;
    }
    return std::string(value);
}

void checkNewerVersion(DoctorReport &report) {
    const auto &environment = report.environment;
    if (auto reason = reasonToSkipNewerVersionCheck(environment)) {
        report.newerVersion = {.status = skipped, .detail = "not checked: " + *reason};
        return;
    }
    auto distTags = environment.fetchDistTags();
    if (!distTags) {
        report.newerVersion = {
            .status = "error",
            .detail = "could not ask the npm registry: " + llvm::toString(distTags.takeError()),
        };
        return;
    }
    if (auto newer = newerVersionOf(environment.toolVersion, *distTags)) {
        report.newerVersion = {
            .status = "available",
            .detail = std::string(ToolName) + " " + newer->second + " is available; this is " +
                      environment.toolVersion + ". Update with: npm install --global " + ToolName + "@" + newer->first,
        };
        report.newerVersionNumber = newer->second;
        report.newerVersionTag = newer->first;
        return;
    }
    report.newerVersion = {.status = "current", .detail = "no newer version on npm"};
}

void checkWorkspace(DoctorReport &report, const std::optional<std::string> &workspace) {
    if (!workspace) {
        report.workspace = {
            .status = skipped,
            .detail = "no --workspace given, so the workspace and git checks were skipped",
        };
        return;
    }
    auto path = normalizedAbsolutePath(*workspace, report.environment.currentDirectory);
    report.workspacePath = path;
    auto loaded = Workspace::load(path);
    if (!loaded) {
        // A missing compile_commands.json is an error that exits with 2, not a refusal with a code.
        report.workspace = {.status = "failed", .detail = llvm::toString(loaded.takeError())};
        return;
    }
    report.workspace = {.status = "loaded", .detail = ""};
    report.workspaceLoadedWith =
        "compile_commands.json (" + std::to_string(loaded->translationUnits().size()) +
        (loaded->translationUnits().size() == 1 ? " translation unit)" : " translation units)");
}

bool isGitMarker(const llvm::Twine &directory) {
    llvm::SmallString<256> dotGit;
    directory.toVector(dotGit);
    llvm::sys::path::append(dotGit, ".git");
    return llvm::sys::fs::exists(dotGit);
}

std::optional<std::string> findGitRoot(const std::string &directory) {
    llvm::SmallString<256> current(directory);
    while (!current.empty()) {
        if (isGitMarker(current)) {
            return std::string(current);
        }
        auto parent = llvm::sys::path::parent_path(current);
        if (parent.empty() || parent == llvm::StringRef(current)) {
            break;
        }
        current = llvm::SmallString<256>(parent);
    }
    return std::nullopt;
}

void checkGit(DoctorReport &report, const std::optional<std::string> &workspace) {
    if (!workspace) {
        report.git = {.status = skipped, .detail = "not checked: no --workspace given"};
        return;
    }
    if (!report.environment.gitIsOnPath()) {
        report.git = {.status = "missing", .detail = "git is not on the path; --commit needs it"};
        return;
    }
    std::string path = normalizedAbsolutePath(*workspace, report.environment.currentDirectory);
    std::string directory = llvm::sys::fs::is_directory(path) ? path : std::string(llvm::sys::path::parent_path(path));
    if (!findGitRoot(directory)) {
        report.git = {
            .status = "not-a-repository",
            .detail = "`" + directory + "` is not in a git repository; --commit needs one",
        };
        return;
    }
    report.git = {.status = "ok", .detail = "git is on the path and the workspace is in a git repository"};
}

void checkSkill(DoctorReport &report) {
    const auto &environment = report.environment;
    if (environment.getVariable("CLAUDECODE") != std::optional<std::string>("1")) {
        report.skill = {
            .status = skipped,
            .detail = "not checked: not running under Claude Code (CLAUDECODE is not 1)",
        };
        return;
    }
    auto skillPathUnder = [](llvm::StringRef claudeDirectory) {
        llvm::SmallString<256> path(claudeDirectory);
        llvm::sys::path::append(path, "skills", ToolName, "SKILL.md");
        return std::string(path);
    };
    std::vector<std::string> candidates;
    auto gitRoot = findGitRoot(environment.currentDirectory);
    llvm::SmallString<256> directory(environment.currentDirectory);
    while (!directory.empty()) {
        llvm::SmallString<256> claudeDirectory(directory);
        llvm::sys::path::append(claudeDirectory, ".claude");
        candidates.push_back(skillPathUnder(claudeDirectory));
        auto parent = llvm::sys::path::parent_path(directory);
        if (!gitRoot || std::string(directory) == *gitRoot || parent.empty() || parent == llvm::StringRef(directory)) {
            break;
        }
        directory = llvm::SmallString<256>(parent);
    }
    auto configured = environment.getVariable("CLAUDE_CONFIG_DIR");
    if (configured && !configured->empty()) {
        candidates.push_back(skillPathUnder(*configured));
    } else {
        llvm::SmallString<256> claudeDirectory(environment.homeDirectory);
        llvm::sys::path::append(claudeDirectory, ".claude");
        candidates.push_back(skillPathUnder(claudeDirectory));
    }
    for (const auto &candidate : candidates) {
        if (llvm::sys::fs::is_regular_file(candidate)) {
            report.skillLocations.push_back(candidate);
        }
    }
    if (report.skillLocations.empty()) {
        report.skill = {
            .status = "not-found",
            .detail = std::string("no skill found; Claude Code may still have it from a place doctor cannot see, "
                                  "such as a plugin. To install one, run: ") +
                      ToolName + " install",
        };
    } else {
        report.skill = {.status = "found", .detail = "Claude Code can find the skill"};
    }
}

} // namespace

bool isExperimentalRefactoring(const std::string &command) {
    return std::ranges::any_of(supportedRefactorings, [&](const DoctorRefactoring &refactoring) {
        return refactoring.name == command && refactoring.experimental;
    });
}

std::optional<std::pair<std::string, std::string>> newerVersionOf(const std::string &installedVersion,
                                                                  const std::map<std::string, std::string> &distTags) {
    std::vector<std::string> tagsToCompare = {"latest"};
    auto installed = parseVersion(installedVersion);
    if (installed && installed->isPrerelease) {
        tagsToCompare.emplace_back("next");
    }
    std::optional<std::pair<std::string, std::string>> newest;
    for (const auto &tag : tagsToCompare) {
        auto found = distTags.find(tag);
        if (found != distTags.end() && isNewer(found->second, installedVersion) &&
            (!newest || isNewer(found->second, newest->second))) {
            newest = std::make_pair(tag, found->second);
        }
    }
    return newest;
}

DoctorEnvironment currentDoctorEnvironment() {
    auto environment = currentEnvironment();
    llvm::SmallString<256> currentDirectory;
    llvm::sys::fs::current_path(currentDirectory);
    llvm::SmallString<256> home;
    llvm::sys::path::home_directory(home);
    DoctorEnvironment doctor{
        .toolVersion = environment.toolVersion,
        .operatingSystem = environment.operatingSystem,
        .runtime = environment.runtime,
        .currentDirectory = std::string(currentDirectory),
        .homeDirectory = std::string(home),
        .getVariable = variableFromProcess,
        .fetchDistTags = {},
        .gitIsOnPath = [] { return static_cast<bool>(llvm::sys::findProgramByName("git")); },
    };
    doctor.fetchDistTags = [] {
        auto configured = variableFromProcess("npm_config_registry");
        return fetchDistTagsWithCurl(configured && !configured->empty() ? *configured : "https://registry.npmjs.org/");
    };
    return doctor;
}

DoctorReport checkDoctor(const std::optional<std::string> &workspace, const DoctorEnvironment &environment) {
    DoctorReport report;
    report.environment = environment;
    report.refactorings = supportedRefactorings;
    checkNewerVersion(report);
    checkWorkspace(report, workspace);
    checkGit(report, workspace);
    checkSkill(report);
    return report;
}

std::string DoctorReport::render() const {
    std::string text = "Tool\n  " + std::string(ToolName) + " " + environment.toolVersion + "\n  " +
                       environment.operatingSystem + "\n  " + environment.runtime + "\n\n";
    text += "Newer version\n  " + newerVersion.detail + "\n\nWorkspace\n";
    if (workspace.status == "loaded") {
        text += "  loaded " + *workspacePath + " with " + *workspaceLoadedWith + "\n";
    } else if (workspace.status == "failed") {
        text += "  FAILED " + workspace.detail + "\n";
    } else {
        text += "  " + workspace.detail + "\n";
    }
    text += "\nRefactorings\n";
    for (const auto &refactoring : refactorings) {
        text +=
            "  " + refactoring.name + (refactoring.experimental ? " (experimental, needs --experimental)" : "") + "\n";
    }
    text += "\nGit\n  " + git.detail + "\n\nSkill\n  " + skill.detail + "\n";
    for (const auto &location : skillLocations) {
        text += "  found: " + location + "\n";
    }
    return text;
}

llvm::json::Value DoctorReport::toJson() const {
    llvm::json::Object newer{{.K = "status", .V = newerVersion.status}, {.K = "detail", .V = newerVersion.detail}};
    if (newerVersionNumber) {
        newer["version"] = *newerVersionNumber;
        newer["tag"] = *newerVersionTag;
    }
    llvm::json::Object workspaceObject{{.K = "status", .V = workspace.status}};
    if (workspacePath) {
        workspaceObject["path"] = *workspacePath;
    }
    if (workspaceLoadedWith) {
        workspaceObject["loadedWith"] = *workspaceLoadedWith;
    }
    if (!workspace.detail.empty()) {
        workspaceObject["message"] = workspace.detail;
    }
    llvm::json::Array refactoringArray;
    for (const auto &refactoring : refactorings) {
        refactoringArray.push_back(llvm::json::Object{
            {.K = "name", .V = refactoring.name},
            {.K = "experimental", .V = refactoring.experimental},
        });
    }
    llvm::json::Array locations;
    for (const auto &location : skillLocations) {
        locations.push_back(location);
    }
    return llvm::json::Object{
        {
            .K = "tool",
            .V =
                llvm::json::Object{
                    {.K = "name", .V = ToolName},
                    {.K = "version", .V = environment.toolVersion},
                    {.K = "operatingSystem", .V = environment.operatingSystem},
                    {.K = "runtime", .V = environment.runtime},
                },
        },
        {.K = "newerVersion", .V = std::move(newer)},
        {.K = "workspace", .V = std::move(workspaceObject)},
        {.K = "refactorings", .V = std::move(refactoringArray)},
        {.K = "git", .V = llvm::json::Object{{.K = "status", .V = git.status}, {.K = "detail", .V = git.detail}}},
        {
            .K = "skill",
            .V =
                llvm::json::Object{
                    {.K = "status", .V = skill.status},
                    {.K = "detail", .V = skill.detail},
                    {.K = "locations", .V = std::move(locations)},
                },
        },
    };
}

} // namespace riktig
