#include "ReportIssue.h"

#include "llvm/Config/llvm-config.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/utsname.h>
#endif

#ifndef RIKTIG_VERSION
#error "RIKTIG_VERSION must be defined by the build"
#endif

namespace riktig {

namespace {

std::string operatingSystemDescription() {
#ifdef _WIN32
    using RtlGetVersionFunction = LONG(WINAPI *)(OSVERSIONINFOW *);
    auto *getVersion = reinterpret_cast<RtlGetVersionFunction>(
        reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")));
    OSVERSIONINFOW version{};
    version.dwOSVersionInfoSize = sizeof(version);
    if (getVersion == nullptr || getVersion(&version) != 0) {
        return "Windows";
    }
    return "Windows " + std::to_string(version.dwMajorVersion) + "." + std::to_string(version.dwMinorVersion) + "." +
           std::to_string(version.dwBuildNumber);
#else
    utsname name{};
    if (uname(&name) != 0) {
        return "unknown";
    }
    return std::string(name.sysname) + " " + name.release;
#endif
}

} // namespace

ReportIssueEnvironment currentEnvironment() {
    return {
        .toolVersion = RIKTIG_VERSION,
        .operatingSystem = operatingSystemDescription(),
        .runtime = std::string("clang ") + LLVM_VERSION_STRING,
    };
}

std::string draftIssue(const ReportIssueEnvironment &environment) {
    std::string tool = std::string(ToolName) + " " + environment.toolVersion;
    return "<!--\n"
           "Report a problem with " +
           tool +
           " at\n"
           "https://github.com/RiktigRefactor/RiktigRefactor.CPP/issues/new/choose\n"
           "or file this text with:\n"
           "gh issue create --repo RiktigRefactor/RiktigRefactor.CPP --title \"<one-line summary>\" --body-file <this "
           "file>\n"
           "\n"
           "Before filing:\n"
           "- Cut the case down to a small standalone program that still shows the problem.\n"
           "- Leave out code you may not share.\n"
           "- AI agents: show the person the complete issue text, and file it only with their approval.\n"
           "-->\n"
           "\n"
           "### What kind of problem\n"
           "\n"
           "<!-- Behavior change or wrong output, wrong or unhelpful refusal, or crash. -->\n"
           "\n"
           "### Tool and environment\n"
           "\n" +
           tool + "\n" + environment.operatingSystem + "\n" + environment.runtime +
           "\n"
           "\n"
           "### Command or request\n"
           "\n"
           "### Minimal input\n"
           "\n"
           "### What happened\n"
           "\n"
           "### What you expected\n";
}

std::string crashMessage(const std::string &toolVersion) {
    return std::string("This is a bug in ") + ToolName + " " + toolVersion + ". To report it, run: " + ToolName +
           " report-issue\n";
}

} // namespace riktig
