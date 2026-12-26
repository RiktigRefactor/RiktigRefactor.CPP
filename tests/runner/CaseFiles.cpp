#include "CaseFiles.h"

#include "EditMap.h"
#include "SourceText.h"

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
    return file.ends_with(".cpp") || file.ends_with(".h") || file.ends_with(".inl");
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
        auto keep = takeMarker("/*keep:|*/");
        auto takeMainMarker = [&](llvm::StringRef marker) {
            auto at = takeMarker(marker);
            if (at && keep && *at < *keep) {
                *keep -= marker.size();
            }
            return at;
        };
        auto cursor = takeMainMarker("/*|*/");
        auto start = takeMainMarker("/*[*/");
        auto end = takeMainMarker("/*]*/");
        if (keep) {
            if (markers.keepFile) {
                throw Failure{"Only one /*keep:|*/ marker is allowed"};
            }
            markers.keepFile = file;
            markers.keep = *keep;
        }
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

static llvm::json::Object position(const std::string &text, unsigned offset) {
    auto at = positionOfOffset(text, offset);
    return llvm::json::Object{{"line", at.line}, {"column", at.column}};
}

Request requestOf(const std::string &refactoring, const llvm::json::Object &options, const Markers &markers,
                  const std::string &workspaceDirectory) {
    const auto *known = findRefactoring(refactoring);
    if (!known) {
        throw Failure{"Unknown refactoring " + refactoring};
    }
    auto text = readFile(workspaceDirectory + "/" + markers.file);
    Request request{
        .refactoring = refactoring,
        .workspace = workspaceDirectory,
        .location = {.file = markers.file,
                     .start = positionOfOffset(text, markers.start),
                     .end = std::nullopt,
                     .selectionPattern = std::nullopt},
        .options = options,
    };
    if (known->location == LocationKind::Range) {
        request.location.end = positionOfOffset(text, markers.end);
    }
    request.options["experimental"] = true;
    if (markers.keepFile) {
        auto keepText = readFile(workspaceDirectory + "/" + *markers.keepFile);
        request.options["keep"] =
            llvm::json::Object{{"file", *markers.keepFile}, {"start", position(keepText, markers.keep)}};
    }
    return request;
}

static std::vector<CompileEntry> entriesOrEveryFile(const std::string &workspaceDirectory,
                                                    const std::vector<CompileEntry> &entries) {
    if (!entries.empty()) {
        return entries;
    }
    std::vector<CompileEntry> everyFile;
    for (const auto &file : listFiles(workspaceDirectory)) {
        if (llvm::StringRef(file).ends_with(".cpp")) {
            everyFile.push_back({.file = file, .arguments = {}});
        }
    }
    return everyFile;
}

void writeCompileCommands(const std::string &workspaceDirectory, const std::string &languageStandard,
                          const std::vector<CompileEntry> &entries) {
    llvm::json::Array commands;
    for (const auto &entry : entriesOrEveryFile(workspaceDirectory, entries)) {
        llvm::json::Array arguments{RIKTIG_TEST_CXX, "-std=" + languageStandard};
        for (const auto &argument : entry.arguments) {
            arguments.push_back(argument);
        }
        for (const std::string &argument :
             {std::string("-c"), entry.file, std::string("-o"), std::string("/dev/null")}) {
            arguments.push_back(argument);
        }
        commands.push_back(llvm::json::Object{
            {"directory", workspaceDirectory}, {"arguments", std::move(arguments)}, {"file", entry.file}});
    }
    std::string text;
    llvm::raw_string_ostream out(text);
    out << llvm::formatv("{0:2}", llvm::json::Value(std::move(commands)));
    writeFile(workspaceDirectory + "/compile_commands.json", out.str());
}

bool isGccAvailable() { return !llvm::StringRef(RIKTIG_TEST_GXX).empty(); }

ProgramOutcome buildAndRun(const std::string &workspaceDirectory, const std::string &languageStandard,
                           Compiler compiler, const std::vector<CompileEntry> &entries,
                           const std::vector<std::string> &linkArguments) {
    const std::string program = compiler == Compiler::Gcc ? RIKTIG_TEST_GXX : RIKTIG_TEST_CXX;
    ProgramOutcome outcome;
    std::string executable = workspaceDirectory + ".program";
    std::string logFile = workspaceDirectory + ".log";
    std::optional<llvm::StringRef> redirects[] = {std::nullopt, llvm::StringRef(logFile), llvm::StringRef(logFile)};
    auto compile = [&](const std::vector<std::string> &arguments) {
        std::vector<llvm::StringRef> argumentRefs(arguments.begin(), arguments.end());
        int status = llvm::sys::ExecuteAndWait(program, argumentRefs, std::nullopt, redirects);
        outcome.log += readFile(logFile);
        return status == 0;
    };
    std::vector<std::string> linking{program, "-std=" + languageStandard, "-w", "-o", executable};
    for (const auto &entry : entriesOrEveryFile(workspaceDirectory, entries)) {
        auto source = workspaceDirectory + "/" + entry.file;
        if (entry.arguments.empty()) {
            linking.push_back(source);
            continue;
        }
        auto object = workspaceDirectory + "." + std::to_string(linking.size()) + ".o";
        // The arguments come before the source, as in compile_commands.json, since `-x c` holds for what follows it.
        std::vector<std::string> compiling{program, "-std=" + languageStandard, "-w"};
        compiling.insert(compiling.end(), entry.arguments.begin(), entry.arguments.end());
        compiling.insert(compiling.end(), {"-c", source, "-o", object});
        if (!compile(compiling)) {
            return outcome;
        }
        linking.push_back(object);
    }
    linking.insert(linking.end(), linkArguments.begin(), linkArguments.end());
    if (!compile(linking)) {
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
