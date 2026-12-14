#include "CaseFiles.h"

#include "EditMap.h"

#include "llvm/Support/FileSystem.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <map>
#include <optional>

namespace riktig::cases {

namespace fs = llvm::sys::fs;
namespace path = llvm::sys::path;

std::string readFile(const std::string &file) {
    auto buffer = llvm::MemoryBuffer::getFile(file);
    if (!buffer) {
        throw Failure{"Cannot read " + file};
    }
    return (*buffer)->getBuffer().str();
}

void writeFile(const std::string &file, const std::string &content) {
    fs::create_directories(path::parent_path(file));
    std::error_code error;
    llvm::raw_fd_ostream out(file, error);
    if (error) {
        throw Failure{"Cannot write " + file + ": " + error.message()};
    }
    out << content;
}

std::vector<std::string> listFiles(const std::string &directory) {
    std::vector<std::string> files;
    std::error_code error;
    for (fs::recursive_directory_iterator it(directory, error), end; it != end && !error; it.increment(error)) {
        if (it->type() == fs::file_type::regular_file) {
            llvm::SmallString<256> relative(llvm::StringRef(it->path()).drop_front(directory.size() + 1));
            path::native(relative, path::Style::posix);
            files.push_back(std::string(relative));
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

bool isSourceFile(llvm::StringRef file) {
    return file.ends_with(".cpp") || file.ends_with(".c") || file.ends_with(".h");
}

static bool isTranslationUnit(llvm::StringRef file) { return file.ends_with(".cpp") || file.ends_with(".c"); }

std::vector<std::string> compileArgumentsOf(const std::string &caseDirectory) {
    auto parsed = llvm::json::parse(readFile(caseDirectory + "/case.json"));
    if (!parsed) {
        throw Failure{"case.json is not valid JSON: " + llvm::toString(parsed.takeError())};
    }
    const auto *object = parsed->getAsObject();
    const auto *arguments = object ? object->getArray("compileArguments") : nullptr;
    if (!arguments) {
        return {"-std=c++20"};
    }
    std::vector<std::string> result;
    for (const auto &argument : *arguments) {
        auto text = argument.getAsString();
        if (!text) {
            throw Failure{"compileArguments in case.json must be strings"};
        }
        result.push_back(text->str());
    }
    return result;
}

Markers copyInputWithoutMarkers(const std::string &inputDirectory, const std::string &workspaceDirectory) {
    Markers markers;
    for (const auto &file : listFiles(inputDirectory)) {
        auto text = readFile(inputDirectory + "/" + file);
        auto takeMarker = [&](llvm::StringRef marker) -> std::optional<unsigned> {
            auto at = text.find(marker.str());
            if (at == std::string::npos) {
                return std::nullopt;
            }
            text.erase(at, marker.size());
            return static_cast<unsigned>(at);
        };
        auto cursor = takeMarker("/*|*/");
        auto start = takeMarker("/*[*/");
        auto end = takeMarker("/*]*/");
        if (cursor || start || end) {
            if (markers.found) {
                throw Failure{"Only one file may hold markers"};
            }
            markers.found = true;
            markers.file = file;
            if (cursor) {
                markers.start = markers.end = *cursor;
            } else if (start && end) {
                markers.start = *start;
                markers.end = *end;
            } else {
                throw Failure{"A selection needs both /*[*/ and /*]*/"};
            }
        }
        writeFile(workspaceDirectory + "/" + file, text);
    }
    if (!markers.found) {
        throw Failure{"No /*|*/ cursor or /*[*/ ... /*]*/ selection in the input"};
    }
    return markers;
}

void createLinks(const std::string &caseDirectory, const std::string &workspaceDirectory) {
    auto parsed = llvm::json::parse(readFile(caseDirectory + "/case.json"));
    if (!parsed) {
        throw Failure{"case.json is not valid JSON: " + llvm::toString(parsed.takeError())};
    }
    const auto *object = parsed->getAsObject();
    for (bool symbolic : {true, false}) {
        const auto *links = object ? object->getObject(symbolic ? "symbolicLinks" : "hardLinks") : nullptr;
        if (!links) {
            continue;
        }
        for (const auto &[link, target] : *links) {
            auto targetPath = target.getAsString();
            if (!targetPath) {
                throw Failure{"The links in case.json must map a path to a string"};
            }
            auto linkPath = workspaceDirectory + "/" + link.str();
            fs::create_directories(path::parent_path(linkPath));
            auto error = symbolic ? fs::create_link(*targetPath, linkPath)
                                  : fs::create_hard_link(workspaceDirectory + "/" + targetPath->str(), linkPath);
            if (error) {
                throw Failure{"Cannot create the link " + link.str() + ": " + error.message()};
            }
        }
    }
}

void writeCompileCommands(const std::string &workspaceDirectory, const std::vector<std::string> &compileArguments) {
    llvm::json::Array commands;
    for (const auto &file : listFiles(workspaceDirectory)) {
        if (isTranslationUnit(file)) {
            llvm::json::Array arguments{RIKTIG_TEST_CXX};
            for (const auto &argument : compileArguments) {
                arguments.push_back(argument);
            }
            for (const std::string &argument : {std::string("-c"), file, std::string("-o"), std::string("/dev/null")}) {
                arguments.push_back(argument);
            }
            commands.push_back(llvm::json::Object{
                {"directory", workspaceDirectory}, {"arguments", std::move(arguments)}, {"file", file}});
        }
    }
    std::string text;
    llvm::raw_string_ostream out(text);
    out << llvm::formatv("{0:2}", llvm::json::Value(std::move(commands)));
    writeFile(workspaceDirectory + "/compile_commands.json", out.str());
}

ProgramOutcome buildAndRun(const std::string &workspaceDirectory, const std::vector<std::string> &compileArguments) {
    ProgramOutcome outcome;
    std::string executable = workspaceDirectory + ".program";
    std::string logFile = workspaceDirectory + ".log";
    std::vector<std::string> arguments{RIKTIG_TEST_CXX};
    arguments.insert(arguments.end(), compileArguments.begin(), compileArguments.end());
    arguments.insert(arguments.end(), {"-w", "-o", executable});
    for (const auto &file : listFiles(workspaceDirectory)) {
        if (isTranslationUnit(file)) {
            arguments.push_back(workspaceDirectory + "/" + file);
        }
    }
    std::vector<llvm::StringRef> argumentRefs(arguments.begin(), arguments.end());
    std::optional<llvm::StringRef> redirects[] = {std::nullopt, llvm::StringRef(logFile), llvm::StringRef(logFile)};
    int compileStatus = llvm::sys::ExecuteAndWait(RIKTIG_TEST_CXX, argumentRefs, std::nullopt, redirects);
    outcome.log = readFile(logFile);
    if (compileStatus != 0) {
        return outcome;
    }
    outcome.compiled = true;
    int runStatus = llvm::sys::ExecuteAndWait(executable, {executable}, std::nullopt, redirects, /*SecondsToWait=*/10);
    outcome.log += readFile(logFile);
    outcome.passed = runStatus == 0;
    return outcome;
}

void applyResult(const RefactoringResult &result, const std::string &workspaceDirectory) {
    std::map<std::string, EditMap> byFile;
    for (const auto &edit : result.edits) {
        auto file = workspaceDirectory + "/" + edit.file;
        if (!byFile[file].add(file, Replacement{edit.startOffset, edit.endOffset - edit.startOffset, edit.newText})) {
            throw Failure{"The result has overlapping edits in " + edit.file};
        }
    }
    for (const auto &[file, edits] : byFile) {
        writeFile(file, edits.apply(file, readFile(file)));
    }
}

std::string describeRefusal(const RefactoringResult &result) {
    std::string text;
    for (const auto &reason : result.reasons) {
        text += reason.code + ": " + reason.message;
        if (reason.location) {
            text += " (" + reason.location->file + ":" + std::to_string(reason.location->start.line) + ":" +
                    std::to_string(reason.location->start.column) + ")";
        }
    }
    return text;
}

} // namespace riktig::cases
