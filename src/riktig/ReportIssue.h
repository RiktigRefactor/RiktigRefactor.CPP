#pragma once

#include <string>

namespace riktig {

constexpr const char *ToolName = "riktig-cpp";

struct ReportIssueEnvironment {
    std::string toolVersion;
    std::string operatingSystem;
    std::string runtime;
};

ReportIssueEnvironment currentEnvironment();

std::string draftIssue(const ReportIssueEnvironment &environment);

std::string crashMessage(const std::string &toolVersion);

} // namespace riktig
