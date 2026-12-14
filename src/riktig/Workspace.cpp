#include "Workspace.h"

#include <algorithm>

#include "clang/Basic/Diagnostic.h"
#include "clang/Basic/FileManager.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Frontend/PCHContainerOperations.h"
#include "clang/Tooling/ArgumentsAdjusters.h"
#include "clang/Tooling/JSONCompilationDatabase.h"
#include "clang/Tooling/Tooling.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/VirtualFileSystem.h"

#ifndef RIKTIG_CLANG_RESOURCE_DIR
#error "RIKTIG_CLANG_RESOURCE_DIR must name clang's resource directory"
#endif
#ifndef RIKTIG_CLANG_RESOURCE_SUFFIX
#error "RIKTIG_CLANG_RESOURCE_SUFFIX must name clang's resource directory relative to the install prefix"
#endif

namespace riktig {

namespace {

// A release archive keeps clang's builtin headers beside bin/, so the tool finds them wherever it is unpacked.
// The build-tree path is the fallback.
std::string clangResourceDirectory() {
    std::string executable = llvm::sys::fs::getMainExecutable(nullptr, nullptr);
    if (!executable.empty()) {
        llvm::SmallString<256> candidate(llvm::sys::path::parent_path(executable));
        llvm::sys::path::append(candidate, "..", RIKTIG_CLANG_RESOURCE_SUFFIX);
        if (llvm::sys::fs::is_directory(candidate)) {
            llvm::sys::path::remove_dots(candidate, /*remove_dot_dot=*/true);
            return std::string(candidate);
        }
    }
    return RIKTIG_CLANG_RESOURCE_DIR;
}

std::vector<std::string> argumentsApartFromOutput(const std::vector<std::string> &commandLine) {
    std::vector<std::string> arguments;
    for (size_t index = 0; index < commandLine.size(); ++index) {
        if (commandLine[index] == "-o") {
            ++index;
        } else {
            arguments.push_back(commandLine[index]);
        }
    }
    return arguments;
}

bool sameApartFromOutput(const clang::tooling::CompileCommand &one, const clang::tooling::CompileCommand &other) {
    return one.Directory == other.Directory &&
           argumentsApartFromOutput(one.CommandLine) == argumentsApartFromOutput(other.CommandLine);
}

// Gives the one command for whatever file it is asked about.
class OneCommandDatabase : public clang::tooling::CompilationDatabase {
  public:
    explicit OneCommandDatabase(clang::tooling::CompileCommand command) : command_(std::move(command)) {}

    [[nodiscard]] std::vector<clang::tooling::CompileCommand>
    getCompileCommands(llvm::StringRef /*FilePath*/) const override {
        return {command_};
    }

  private:
    clang::tooling::CompileCommand command_;
};

} // namespace

std::optional<llvm::sys::fs::UniqueID> identityOfFile(const std::string &absolutePath) {
    llvm::sys::fs::UniqueID identity;
    if (llvm::sys::fs::getUniqueID(absolutePath, identity)) {
        return std::nullopt;
    }
    return identity;
}

std::string normalizedAbsolutePath(llvm::StringRef path, llvm::StringRef baseDirectory) {
    llvm::SmallString<256> result(path);
    if (!llvm::sys::path::is_absolute(result)) {
        llvm::SmallString<256> joined(baseDirectory);
        llvm::sys::path::append(joined, path);
        result = joined;
    }
    llvm::sys::path::remove_dots(result, /*remove_dot_dot=*/true);
    llvm::sys::path::native(result);
    return std::string(result);
}

static std::string commonDirectory(llvm::StringRef first, llvm::StringRef second) {
    llvm::SmallVector<llvm::StringRef> firstParts;
    llvm::SmallVector<llvm::StringRef> secondParts;
    for (auto it = llvm::sys::path::begin(first); it != llvm::sys::path::end(first); ++it) {
        firstParts.push_back(*it);
    }
    for (auto it = llvm::sys::path::begin(second); it != llvm::sys::path::end(second); ++it) {
        secondParts.push_back(*it);
    }
    llvm::SmallString<256> common;
    for (size_t index = 0; index < firstParts.size() && index < secondParts.size(); ++index) {
        if (firstParts[index] != secondParts[index]) {
            break;
        }
        llvm::sys::path::append(common, firstParts[index]);
    }
    return std::string(common);
}

llvm::Expected<Workspace> Workspace::load(llvm::StringRef compileCommandsPath) {
    llvm::SmallString<256> absolute(compileCommandsPath);
    if (auto error = llvm::sys::fs::make_absolute(absolute)) {
        return llvm::createStringError(error, "Cannot resolve %s", compileCommandsPath.str().c_str());
    }
    llvm::sys::path::remove_dots(absolute, true);
    if (llvm::sys::fs::is_directory(absolute)) {
        llvm::sys::path::append(absolute, "compile_commands.json");
    }
    if (!llvm::sys::fs::exists(absolute)) {
        return llvm::createStringError(std::errc::no_such_file_or_directory,
                                       "No compile_commands.json at %s. The tool needs one to resolve macros and "
                                       "includes; CMake writes it with -DCMAKE_EXPORT_COMPILE_COMMANDS=ON.",
                                       absolute.c_str());
    }
    std::string errorMessage;
    auto database = clang::tooling::JSONCompilationDatabase::loadFromFile(
        absolute, errorMessage, clang::tooling::JSONCommandLineSyntax::AutoDetect);
    if (!database) {
        return llvm::createStringError(std::errc::invalid_argument, "%s", errorMessage.c_str());
    }
    Workspace workspace;
    std::string root(llvm::sys::path::parent_path(absolute));
    for (const auto &command : database->getAllCompileCommands()) {
        auto file = normalizedAbsolutePath(command.Filename, command.Directory);
        if (std::ranges::find(workspace.translationUnits_, file) == workspace.translationUnits_.end()) {
            workspace.translationUnits_.push_back(file);
        }
        auto &commands = (*workspace.commands_)[file];
        if (std::ranges::none_of(commands, [&](const auto &other) { return sameApartFromOutput(other, command); })) {
            commands.push_back(command);
        }
        root = commonDirectory(root, llvm::sys::path::parent_path(file));
    }
    workspace.root_ = root;
    workspace.database_ = std::move(database);
    return workspace;
}

bool Workspace::contains(llvm::StringRef absolutePath) const {
    llvm::StringRef path(absolutePath);
    if (!path.starts_with(root_)) {
        return false;
    }
    auto rest = path.drop_front(root_.size());
    return !rest.empty() && llvm::sys::path::is_separator(rest.front());
}

std::string Workspace::displayPath(llvm::StringRef absolutePath) const {
    if (!contains(absolutePath)) {
        return absolutePath.str();
    }
    llvm::SmallString<256> relative(absolutePath.drop_front(root_.size() + 1));
    llvm::sys::path::native(relative, llvm::sys::path::Style::posix);
    return std::string(relative);
}

std::string Workspace::absolutePath(llvm::StringRef pathRelativeToRootOrAbsolute) const {
    return normalizedAbsolutePath(pathRelativeToRootOrAbsolute, root_);
}

Workspace Workspace::withOnlyTranslationUnit(const std::string &translationUnit) const {
    Workspace copy = *this;
    copy.translationUnits_ = {translationUnit};
    return copy;
}

llvm::Expected<std::string> Workspace::read(llvm::StringRef absolutePath, const FileOverlay &overlay) const {
    if (auto overlaid = overlay.find(absolutePath.str()); overlaid != overlay.end()) {
        return overlaid->second;
    }
    auto buffer = llvm::MemoryBuffer::getFile(absolutePath);
    if (!buffer) {
        return llvm::createStringError(buffer.getError(), "Cannot read %s", absolutePath.str().c_str());
    }
    return (*buffer)->getBuffer().str();
}

namespace {

class ErrorCollector : public clang::DiagnosticConsumer {
  public:
    explicit ErrorCollector(std::vector<std::string> &errors) : errors_(errors) {}

    void HandleDiagnostic(clang::DiagnosticsEngine::Level level, const clang::Diagnostic &info) override {
        clang::DiagnosticConsumer::HandleDiagnostic(level, info);
        if (level < clang::DiagnosticsEngine::Error) {
            return;
        }
        llvm::SmallString<256> message;
        info.FormatDiagnostic(message);
        std::string where;
        if (info.hasSourceManager() && info.getLocation().isValid()) {
            auto presumed = info.getSourceManager().getPresumedLoc(info.getLocation());
            if (presumed.isValid()) {
                where = std::string(presumed.getFilename()) + ":" + std::to_string(presumed.getLine()) + ":" +
                        std::to_string(presumed.getColumn()) + ": ";
            }
        }
        errors_.push_back(where + std::string(message));
    }

  private:
    std::vector<std::string> &errors_;
};

TranslationUnitFacts factsOf(const Workspace &workspace, clang::ASTUnit &unit) {
    TranslationUnitFacts facts;
    facts.compiledAsCPlusPlus = unit.getLangOpts().CPlusPlus;
    facts.filesRead.insert(normalizedAbsolutePath(unit.getMainFileName(), workspace.root()));
    auto &sourceManager = unit.getSourceManager();
    auto addRead = [&](llvm::StringRef name) {
        llvm::SmallString<256> path(name);
        sourceManager.getFileManager().makeAbsolutePath(path);
        llvm::sys::path::remove_dots(path, true);
        facts.filesRead.insert(std::string(path));
    };
    for (auto it = sourceManager.fileinfo_begin(); it != sourceManager.fileinfo_end(); ++it) {
        addRead(it->first.getName());
    }
    // The file manager keeps one entry for the names of one file; each inclusion keeps the name it was included by.
    for (unsigned index = 0; index < sourceManager.local_sloc_entry_size(); ++index) {
        const auto &entry = sourceManager.getLocalSLocEntry(index);
        if (entry.isFile()) {
            if (auto file = entry.getFile().getContentCache().OrigEntry) {
                addRead(file->getName());
            }
        }
    }
    for (const auto &path : facts.filesRead) {
        if (auto identity = identityOfFile(path)) {
            facts.namesByIdentity[*identity].insert(path);
        } else if (!facts.fileOfUnknownIdentity) {
            facts.fileOfUnknownIdentity = path;
        }
    }
    return facts;
}

} // namespace

ParsedWorkspace parse(const Workspace &workspace, const FileOverlay &overlay) {
    ParsedWorkspace parsed;
    ErrorCollector collector(parsed.errors);
    // Each translation unit gets its own file manager whose working directory is the compile command's directory,
    // so relative file names can be made absolute after parsing.
    for (const auto &translationUnit : workspace.translationUnits()) {
        auto memory = llvm::makeIntrusiveRefCnt<llvm::vfs::InMemoryFileSystem>();
        for (const auto &[path, content] : overlay) {
            memory->addFile(path, 0, llvm::MemoryBuffer::getMemBufferCopy(content, path));
        }
        auto fileSystem = llvm::makeIntrusiveRefCnt<llvm::vfs::OverlayFileSystem>(llvm::vfs::getRealFileSystem());
        fileSystem->pushOverlay(memory);
        const auto &commands = workspace.commandsOf(translationUnit);
        if (commands.size() != 1) {
            parsed.parsedEveryTranslationUnit = false;
            parsed.translationUnitsWithSeveralCommands.push_back(translationUnit);
            continue;
        }
        OneCommandDatabase database(commands.front());
        clang::FileSystemOptions options;
        options.WorkingDir = commands.front().Directory;
        auto files = llvm::makeIntrusiveRefCnt<clang::FileManager>(options, fileSystem);
        clang::tooling::ClangTool tool(database, {translationUnit}, std::make_shared<clang::PCHContainerOperations>(),
                                       fileSystem, files);
        tool.appendArgumentsAdjuster(clang::tooling::getInsertArgumentAdjuster(
            {"-resource-dir=" + clangResourceDirectory(), "-Xclang", "-detailed-preprocessing-record", "-fsyntax-only"},
            clang::tooling::ArgumentInsertPosition::END));
        tool.setDiagnosticConsumer(&collector);
        std::vector<std::unique_ptr<clang::ASTUnit>> units;
        if (tool.buildASTs(units) != 0 || units.size() != 1) {
            parsed.parsedEveryTranslationUnit = false;
        }
        if (overlay.empty() && units.size() == 1) {
            workspace.recordFactsSeenWhenParsed(translationUnit, factsOf(workspace, *units.front()));
        }
        for (auto &unit : units) {
            unit->getDiagnostics().setClient(new clang::IgnoringDiagConsumer(), /*ShouldOwnClient=*/true);
            parsed.units.push_back(std::move(unit));
        }
    }
    return parsed;
}

std::optional<std::string> whyWorkspaceDidNotParse(const Workspace &workspace, const ParsedWorkspace &parsed) {
    if (!parsed.translationUnitsWithSeveralCommands.empty()) {
        const auto &translationUnit = parsed.translationUnitsWithSeveralCommands.front();
        return "compile_commands.json gives " + workspace.displayPath(translationUnit) + " " +
               std::to_string(workspace.commandsOf(translationUnit).size()) +
               " different commands, and the tool parses each file with one command only; list the file once, or "
               "with the same command each time.";
    }
    if (!parsed.parsedEveryTranslationUnit || !parsed.errors.empty()) {
        return "The workspace must compile before it can be refactored; " +
               (parsed.errors.empty() ? std::string("a translation unit could not be parsed") : parsed.errors[0]) + ".";
    }
    return std::nullopt;
}

} // namespace riktig
