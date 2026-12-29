#include "Workspace.h"

#include <algorithm>
#include <functional>
#include <set>

#include "clang/Basic/Diagnostic.h"
#include "clang/Basic/FileManager.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/FrontendAction.h"
#include "clang/Frontend/PCHContainerOperations.h"
#include "clang/Lex/Preprocessor.h"
#include "clang/Tooling/ArgumentsAdjusters.h"
#include "clang/Tooling/JSONCompilationDatabase.h"
#include "clang/Tooling/Tooling.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/SHA256.h"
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

} // namespace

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

// CMake compiles with a precompiled header as `-include-pch x.pch -include x`, each argument after an `-Xclang`. The
// precompiled file may be missing or made by another compiler, and the header is the same code, with locations.
static std::vector<std::string> withoutPrecompiledHeader(const std::vector<std::string> &arguments) {
    std::vector<size_t> own; // the indexes of the arguments other than `-Xclang`
    for (size_t index = 0; index < arguments.size(); ++index) {
        if (arguments[index] != "-Xclang") {
            own.push_back(index);
        }
    }
    auto isIncluded = [&](llvm::StringRef header) {
        for (size_t at = 0; at + 1 < own.size(); ++at) {
            if (arguments[own[at]] == "-include" && arguments[own[at + 1]] == header) {
                return true;
            }
        }
        return false;
    };
    std::set<size_t> dropped;
    for (size_t at = 0; at + 1 < own.size(); ++at) {
        llvm::StringRef file = arguments[own[at + 1]];
        if (arguments[own[at]] != "-include-pch" || !file.consume_back(".pch") || !isIncluded(file)) {
            continue;
        }
        for (size_t index : {own[at], own[at + 1]}) {
            dropped.insert(index);
            if (index > 0 && arguments[index - 1] == "-Xclang") {
                dropped.insert(index - 1);
            }
        }
    }
    std::vector<std::string> kept;
    for (size_t index = 0; index < arguments.size(); ++index) {
        if (!dropped.contains(index)) {
            kept.push_back(arguments[index]);
        }
    }
    return kept;
}

// Two entries that differ only in the files they write compile the same program.
static std::vector<std::string> whatDecidesTheMeaning(const clang::tooling::CompileCommand &command,
                                                      const std::string &file) {
    auto arguments = clang::tooling::getClangStripOutputAdjuster()(command.CommandLine, command.Filename);
    arguments = clang::tooling::getClangStripDependencyFileAdjuster()(arguments, command.Filename);
    arguments.push_back(command.Directory);
    arguments.push_back(file);
    return arguments;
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
    std::vector<CompilationContext> contexts;
    std::set<std::vector<std::string>> known;
    for (auto &command : database->getAllCompileCommands()) {
        auto file = normalizedAbsolutePath(command.Filename, command.Directory);
        root = commonDirectory(root, llvm::sys::path::parent_path(file));
        command.CommandLine = withoutPrecompiledHeader(command.CommandLine);
        if (known.insert(whatDecidesTheMeaning(command, file)).second) {
            contexts.push_back({.file = std::move(file), .command = std::move(command)});
        }
    }
    workspace.root_ = root;
    workspace.contexts_ = std::make_shared<const std::vector<CompilationContext>>(std::move(contexts));
    return workspace;
}

Workspace Workspace::seenFrom(size_t contextIndex) const {
    Workspace seen = *this;
    seen.seenFrom_ = contextIndex;
    return seen;
}

void Workspace::forgetParses() const { parses_->clear(); }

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

std::optional<std::string> Workspace::analyzedText(llvm::StringRef absolutePath) const {
    auto found = analyzed_->find(absolutePath.str());
    return found == analyzed_->end() ? std::nullopt : std::optional(found->second);
}

void Workspace::recordAnalyzedText(const std::string &absolutePath, llvm::StringRef text) const {
    analyzed_->try_emplace(absolutePath, text.str());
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

// Holds one command, where a compilation database holds every command for a file.
class OneCommand : public clang::tooling::CompilationDatabase {
  public:
    explicit OneCommand(clang::tooling::CompileCommand command) : command_(std::move(command)) {}

    [[nodiscard]] std::vector<clang::tooling::CompileCommand>
    getCompileCommands(llvm::StringRef /*FilePath*/) const override {
        return {command_};
    }

  private:
    clang::tooling::CompileCommand command_;
};

// Each translation unit gets its own file manager whose working directory is the compile command's directory,
// so relative file names can be made absolute after parsing.
void withClangTool(const Workspace &workspace, size_t contextIndex, const FileOverlay &overlay,
                   std::vector<std::string> arguments,
                   const std::function<void(clang::tooling::ClangTool &tool)> &use) {
    const auto &context = workspace.contexts()[contextIndex];
    auto memory = llvm::makeIntrusiveRefCnt<llvm::vfs::InMemoryFileSystem>();
    for (const auto &[path, content] : overlay) {
        memory->addFile(path, 0, llvm::MemoryBuffer::getMemBufferCopy(content, path));
    }
    auto fileSystem = llvm::makeIntrusiveRefCnt<llvm::vfs::OverlayFileSystem>(llvm::vfs::getRealFileSystem());
    fileSystem->pushOverlay(memory);
    clang::FileSystemOptions options;
    options.WorkingDir = context.command.Directory;
    auto files = llvm::makeIntrusiveRefCnt<clang::FileManager>(options, fileSystem);
    OneCommand database(context.command);
    clang::tooling::ClangTool tool(database, {context.file}, std::make_shared<clang::PCHContainerOperations>(),
                                   fileSystem, files);
    arguments.insert(arguments.begin(), "-resource-dir=" + clangResourceDirectory());
    tool.appendArgumentsAdjuster(
        clang::tooling::getInsertArgumentAdjuster(arguments, clang::tooling::ArgumentInsertPosition::END));
    use(tool);
}

std::shared_ptr<ParsedUnit> parseUnit(const Workspace &workspace, size_t contextIndex, const FileOverlay &overlay) {
    auto parsed = std::make_shared<ParsedUnit>();
    parsed->contextIndex = contextIndex;
    ErrorCollector collector(parsed->errors);
    std::vector<std::unique_ptr<clang::ASTUnit>> units;
    withClangTool(workspace, contextIndex, overlay, {"-Xclang", "-detailed-preprocessing-record", "-fsyntax-only"},
                  [&](clang::tooling::ClangTool &tool) {
                      tool.setDiagnosticConsumer(&collector);
                      if (tool.buildASTs(units) != 0) {
                          units.clear();
                      }
                  });
    if (units.size() != 1) {
        return parsed;
    }
    const auto &directory = workspace.contexts()[contextIndex].command.Directory;
    auto &sources = units.front()->getSourceManager();
    for (auto file = sources.fileinfo_begin(); file != sources.fileinfo_end(); ++file) {
        auto path = normalizedAbsolutePath(file->first.getName(), directory);
        workspace.recordFileRead(path);
        if (!workspace.contains(path) || overlay.contains(path)) {
            continue;
        }
        if (auto buffer = sources.getMemoryBufferForFileOrNone(file->first)) {
            workspace.recordAnalyzedText(path, buffer->getBuffer());
        }
    }
    units.front()->getDiagnostics().setClient(new clang::IgnoringDiagConsumer(), /*ShouldOwnClient=*/true);
    parsed->ast = std::move(units.front());
    return parsed;
}

bool readsAny(const Workspace &workspace, const ParsedUnit &unit, const FileOverlay &overlay) {
    if (!unit.ast) {
        return true;
    }
    auto &sources = unit.ast->getSourceManager();
    const auto &directory = workspace.contexts()[unit.contextIndex].command.Directory;
    for (auto file = sources.fileinfo_begin(); file != sources.fileinfo_end(); ++file) {
        if (overlay.contains(normalizedAbsolutePath(file->first.getName(), directory))) {
            return true;
        }
    }
    return false;
}

class HashTokens : public clang::PreprocessorFrontendAction {
  public:
    explicit HashTokens(std::optional<std::string> &hash) : hash_(hash) {}

  protected:
    void ExecuteAction() override {
        auto &preprocessor = getCompilerInstance().getPreprocessor();
        llvm::SHA256 hash;
        preprocessor.EnterMainSourceFile();
        clang::Token token;
        llvm::SmallString<64> buffer;
        for (preprocessor.Lex(token); token.isNot(clang::tok::eof); preprocessor.Lex(token)) {
            llvm::StringRef text;
            if (!token.isAnnotation()) {
                buffer.clear();
                text = preprocessor.getSpelling(token, buffer);
            }
            hash.update(std::to_string(token.getKind()) + " " + std::to_string(text.size()) + " ");
            hash.update(text);
        }
        if (!preprocessor.getDiagnostics().hasFatalErrorOccurred()) {
            hash_ = llvm::toHex(hash.final());
        }
    }

  private:
    std::optional<std::string> &hash_;
};

class HashTokensFactory : public clang::tooling::FrontendActionFactory {
  public:
    explicit HashTokensFactory(std::optional<std::string> &hash) : hash_(hash) {}

    std::unique_ptr<clang::FrontendAction> create() override { return std::make_unique<HashTokens>(hash_); }

  private:
    std::optional<std::string> &hash_;
};

} // namespace

std::optional<std::string> hashOfPreprocessedTokens(const Workspace &workspace, size_t contextIndex,
                                                    const FileOverlay &overlay) {
    std::optional<std::string> hash;
    HashTokensFactory factory(hash);
    clang::IgnoringDiagConsumer ignored;
    // A line number can become a part of a name or a string.
    std::vector<std::string> withoutPlaceAndTime{
        "-D__LINE__=1", "-D__DATE__=\"\"", "-D__TIME__=\"\"", "-D__TIMESTAMP__=\"\"", "-w",
    };
    withClangTool(workspace, contextIndex, overlay, withoutPlaceAndTime, [&](clang::tooling::ClangTool &tool) {
        tool.setDiagnosticConsumer(&ignored);
        tool.run(&factory);
    });
    return hash;
}

ParsedWorkspace parse(const Workspace &workspace, const FileOverlay &overlay) {
    // The unedited workspace, and the last two results of edits: a refactoring may try a second form.
    constexpr size_t ParsesKept = 3;
    auto &parses = *workspace.parses_;
    auto known = llvm::find_if(parses, [&](const auto &parse) { return parse.overlay == overlay; });
    if (known == parses.end()) {
        if (parses.size() == ParsesKept) {
            parses.erase(parses.begin() + (parses.front().overlay.empty() ? 1 : 0));
        }
        Workspace::Parse added{.overlay = overlay, .units = {}};
        const auto *unedited = !parses.empty() && parses.front().overlay.empty() ? &parses.front() : nullptr;
        for (size_t index = 0; index < workspace.contexts().size(); ++index) {
            bool isUnchanged = unedited && !readsAny(workspace, *unedited->units[index], overlay);
            added.units.push_back(isUnchanged ? unedited->units[index] : parseUnit(workspace, index, overlay));
        }
        parses.push_back(std::move(added));
        known = parses.end() - 1;
    }
    ParsedWorkspace parsed;
    parsed.units = known->units;
    bool isEdited = !overlay.empty();
    if (workspace.seenFrom_) {
        auto first = parsed.units.begin() + static_cast<std::ptrdiff_t>(*workspace.seenFrom_);
        std::rotate(parsed.units.begin(), first, first + 1);
        parsed.onlyFirstIsVerified = true;
    }
    for (const auto &unit : parsed.units) {
        // What another context makes of the edits is found out when the refactoring is seen from that one.
        if (isEdited && parsed.onlyFirstIsVerified && unit != parsed.units.front()) {
            continue;
        }
        parsed.parsedEveryTranslationUnit = parsed.parsedEveryTranslationUnit && unit->ast;
        llvm::append_range(parsed.errors, unit->errors);
    }
    llvm::erase_if(parsed.units, [](const auto &unit) { return !unit->ast; });
    return parsed;
}

} // namespace riktig
