// Usage: riktig-cpp-report-issue-test <approved draft>
// Compares the draft issue, with fixed environment lines, against the approved text.

#include "ReportIssue.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>

int main(int argc, char **argv) {
    if (argc != 2) {
        std::cerr << "Usage: riktig-cpp-report-issue-test <approved draft>\n";
        return 2;
    }
    std::ifstream approvedFile(argv[1], std::ios::binary);
    std::stringstream approvedBuffer;
    approvedBuffer << approvedFile.rdbuf();
    std::string approved = approvedBuffer.str();

    auto actual = riktig::draftIssue(
        {.toolVersion = "0.1.1", .operatingSystem = "Windows 10.0.26300", .runtime = "clang 23.1.6"});
    if (actual != approved) {
        std::cerr << "Draft differs from " << argv[1] << ". Actual:\n" << actual;
        return 1;
    }
    auto crash = riktig::crashMessage("0.1.1");
    if (crash != "This is a bug in riktig-cpp 0.1.1. To report it, run: riktig-cpp report-issue\n") {
        std::cerr << "Unexpected crash message: " << crash;
        return 1;
    }
    return 0;
}
