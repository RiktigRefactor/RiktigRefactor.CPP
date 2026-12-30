#include "CommitMessages.h"

#include "CommentedDeclaration.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "ReportIssue.h"
#include "SourceText.h"

#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/FormatVariadic.h"

#include <set>
#include <vector>

namespace riktig {

using namespace clang;

namespace {

std::string quoted(const std::string &name) { return "`" + name + "`"; }

// The declaration's own name, without the template arguments that clang gives to a constructor's.
std::string ownName(const NamedDecl *declaration) {
    if (const auto *constructor = dyn_cast<CXXConstructorDecl>(declaration)) {
        return constructor->getParent()->getNameAsString();
    }
    if (const auto *destructor = dyn_cast<CXXDestructorDecl>(declaration)) {
        return "~" + destructor->getParent()->getNameAsString();
    }
    return declaration->getNameAsString();
}

// The scopes around the declaration that have a name, each followed by `::`. A lambda has none.
std::string qualifierOf(const NamedDecl *declaration) {
    std::string qualifier;
    for (const auto *context = declaration->getDeclContext(); context; context = context->getParent()) {
        const auto *scope = dyn_cast<NamedDecl>(context);
        const auto *record = dyn_cast<CXXRecordDecl>(context);
        const auto *method = dyn_cast<CXXMethodDecl>(context);
        const auto *enumeration = dyn_cast<EnumDecl>(context);
        bool isLambda = (record && record->isLambda()) || (method && method->getParent()->isLambda());
        if (!scope || isLambda || (enumeration && !enumeration->isScoped())) {
            continue;
        }
        if (auto name = ownName(scope); !name.empty()) {
            qualifier = name + "::" + qualifier;
        }
    }
    return qualifier;
}

std::string qualifiedName(const NamedDecl *declaration) { return qualifierOf(declaration) + ownName(declaration); }

// The innermost function that has a name and whose definition holds the offset.
struct EnclosingFunctionFinder : RecursiveASTVisitor<EnclosingFunctionFinder> {
    EnclosingFunctionFinder(const SourceManager &sourceManager, const FileOffset &place)
        : sourceManager(sourceManager), place(place) {}

    bool VisitFunctionDecl(FunctionDecl *function) {
        const auto *method = dyn_cast<CXXMethodDecl>(function);
        if (!function->doesThisDeclarationHaveABody() || function->isImplicit() ||
            (method && method->getParent()->isLambda())) {
            return true;
        }
        auto begin = fileOffsetOf(sourceManager, sourceManager.getExpansionLoc(function->getBeginLoc()));
        auto end = fileOffsetOf(sourceManager, sourceManager.getExpansionLoc(function->getEndLoc()));
        // A function inside another is visited after it.
        if (begin && end && begin->file == place.file && end->file == place.file && begin->offset <= place.offset &&
            place.offset <= end->offset) {
            found = function;
        }
        return true;
    }

    const SourceManager &sourceManager;
    const FileOffset &place;
    const FunctionDecl *found = nullptr;
};

// Finds the names of a subject in the workspace as it is before or after the change.
class Names {
  public:
    Names(const Workspace &workspace, const FileOverlay &overlay)
        : workspace_(workspace), overlay_(overlay), parsed_(parse(workspace, overlay)),
          units_(collectBindings(workspace, parsed_)) {}

    // What the identifier at the place names; a constructor or destructor stands for its class where `ofClass` is set.
    [[nodiscard]] const NamedDecl *at(const FileOffset &place, bool ofClass = false) const {
        auto text = workspace_.read(place.file, overlay_);
        if (!text) {
            llvm::consumeError(text.takeError());
            return nullptr;
        }
        auto start = identifierStartAround(*text, place.offset);
        if (!start) {
            return nullptr;
        }
        for (const auto &unit : units_) {
            auto named = unit.namedAtToken.find(FileOffset{.file = place.file, .offset = *start});
            if (named == unit.namedAtToken.end()) {
                continue;
            }
            for (const auto *declaration : named->second) {
                if (declaration->isImplicit() && !isa<CXXRecordDecl>(declaration)) {
                    continue;
                }
                const auto *method = dyn_cast<CXXMethodDecl>(declaration);
                if (ofClass && method && isa<CXXConstructorDecl, CXXDestructorDecl>(method)) {
                    return method->getParent();
                }
                return declaration;
            }
        }
        return nullptr;
    }

    [[nodiscard]] const FunctionDecl *functionAround(const FileOffset &place) const {
        for (const auto &unit : units_) {
            if (unit.timesCompiled(place.file, place.offset) == 0) {
                continue;
            }
            auto &context = unit.unit->getASTContext();
            EnclosingFunctionFinder finder(context.getSourceManager(), place);
            finder.TraverseDecl(context.getTranslationUnitDecl());
            if (finder.found) {
                return finder.found;
            }
        }
        return nullptr;
    }

    [[nodiscard]] const NamedDecl *commentedAt(const FileOffset &place, const std::string &text) const {
        for (const auto &unit : units_) {
            const auto *declaration =
                unit.inclusions.contains(place.file) ? commentedDeclaration(unit, place, text) : nullptr;
            if (declaration) {
                return declaration;
            }
        }
        return nullptr;
    }

    // The declaration of a name that the refactoring has added, so nothing else in the workspace has it.
    [[nodiscard]] const NamedDecl *added(llvm::StringRef name) const {
        for (const auto &unit : units_) {
            for (const auto *declaration : unit.declarations) {
                if (declaration->getIdentifier() && declaration->getName() == name) {
                    return declaration;
                }
            }
        }
        return nullptr;
    }

  private:
    const Workspace &workspace_;
    const FileOverlay &overlay_;
    ParsedWorkspace parsed_;
    TranslationUnitList units_;
};

bool changesCommentsOnly(const Refactoring &refactoring) {
    return refactoring.name == "change-comment" || refactoring.name == "remove-comment";
}

class SubjectWriter {
  public:
    SubjectWriter(const Workspace &workspace, const AcceptedRequest &request, const RefactoringResult &result)
        : workspace_(workspace), request_(request), text_(textOf(workspace, request.file)), overlay_(after(result)),
          names_(workspace, unedited_), place_{.file = request.file, .offset = startOfTheTarget()} {}

    [[nodiscard]] std::string subject() const {
        llvm::StringRef name = request_.refactoring.name;
        const std::string &title = request_.refactoring.title;
        if (name == "rename") {
            const auto *symbol = names_.at(place_, /*ofClass=*/true);
            std::string qualifier = symbol ? qualifierOf(symbol) : "";
            std::string oldName = symbol ? ownName(symbol) : "";
            return "Rename " + quoted(qualifier + oldName) + " -> " + quoted(qualifier + option("newName"));
        }
        if (name == "extract-iife") {
            return "Extract IIFE" + aroundTheTarget("in");
        }
        if (name == "extract-method") {
            return "Extract Method " + quoted(addedName("newName")) + aroundTheTarget("from");
        }
        if (name == "extract-constant") {
            return "Extract Constant " + quoted(addedName("newName"));
        }
        if (name == "extract-variable") {
            return "Extract Variable " + quoted(option("newName")) + aroundTheTarget("in");
        }
        if (name == "extract-object-from-arguments") {
            return "Extract Object " + quoted(addedName("typeName")) + " from Arguments of " + target();
        }
        if (name == "make-method-static") {
            return "Make Static " + target();
        }
        if (name == "convert-to-instance-method") {
            return "Make Instance " + target() + " on " + quoted(classOfTheReceiver());
        }
        if (name == "move-static-member") {
            const auto *member = names_.at(place_);
            llvm::StringRef to = *request_.options.getString("target");
            to.consume_front("::");
            return "Move " + target() + " -> " +
                   quoted(to.str() + (to.empty() ? "" : "::") + (member ? ownName(member) : ""));
        }
        if (name == "replace-duplicate-method") {
            const auto *kept = request_.keep ? names_.at(*request_.keep) : nullptr;
            return "Replace Duplicate " + target() + " with " + quoted(kept ? qualifiedName(kept) : "");
        }
        if (name == "replace-parameter-with-value") {
            return "Replace Parameter " + variableOf("of") + " with Value";
        }
        if (name == "inline-function") {
            return title + " " + target();
        }
        if (name == "inline-variable" || name == "remove-dead-assignment") {
            return title + " " + variableOf("in");
        }
        if (name == "remove-unused-include") {
            return title + " " + quoted(includedHeader());
        }
        if (changesCommentsOnly(request_.refactoring)) {
            const auto *declaration = names_.commentedAt(place_, text_);
            return title + " in " +
                   quoted(declaration ? qualifiedName(declaration) : workspace_.displayPath(request_.file));
        }
        return title + aroundTheTarget("in");
    }

  private:
    static std::string textOf(const Workspace &workspace, const std::string &file) {
        auto text = workspace.read(file);
        if (!text) {
            llvm::consumeError(text.takeError());
            return "";
        }
        return *text;
    }

    [[nodiscard]] FileOverlay after(const RefactoringResult &result) const {
        FileOverlay overlay;
        auto files = editedFiles(workspace_, result.edits);
        if (!files) {
            llvm::consumeError(files.takeError());
            return overlay;
        }
        for (const auto &file : *files) {
            overlay[file.path] = file.after;
        }
        return overlay;
    }

    // Past any space that a selection starts with.
    [[nodiscard]] unsigned startOfTheTarget() const {
        unsigned offset = offsetOfPosition(text_, request_.at.start).value_or(0);
        while (offset < text_.size() && llvm::isSpace(text_[offset])) {
            ++offset;
        }
        return offset;
    }

    [[nodiscard]] std::string option(llvm::StringRef name) const {
        return request_.options.getString(name).value_or("").str();
    }

    [[nodiscard]] std::string target() const {
        const auto *declaration = names_.at(place_);
        return quoted(declaration ? qualifiedName(declaration) : "");
    }

    // Nothing in the initializer of a variable outside a function, which can hold a lambda.
    [[nodiscard]] std::string aroundTheTarget(const std::string &preposition) const {
        const auto *function = names_.functionAround(place_);
        return function ? " " + preposition + " " + quoted(qualifiedName(function)) : "";
    }

    [[nodiscard]] std::string addedName(llvm::StringRef optionName) const {
        auto name = option(optionName);
        const auto *declaration = Names(workspace_, overlay_).added(name);
        return declaration ? qualifiedName(declaration) : name;
    }

    // The variable at the cursor, and the function that has it.
    [[nodiscard]] std::string variableOf(const std::string &preposition) const {
        const auto *variable = names_.at(place_);
        return quoted(variable ? ownName(variable) : "") + aroundTheVariable(variable, preposition);
    }

    [[nodiscard]] std::string aroundTheVariable(const NamedDecl *variable, const std::string &preposition) const {
        auto qualifier = llvm::StringRef(variable ? qualifierOf(variable) : "").str();
        if (qualifier.empty()) {
            return "";
        }
        return " " + preposition + " " + quoted(qualifier.substr(0, qualifier.size() - 2));
    }

    [[nodiscard]] std::string classOfTheReceiver() const {
        const auto *function = dyn_cast_or_null<FunctionDecl>(names_.at(place_));
        if (function) {
            for (const auto *parameter : function->parameters()) {
                const auto *record = parameter->getType().getNonReferenceType()->getAsCXXRecordDecl();
                if (record && parameter->getName() == option("receiver")) {
                    return qualifiedName(record);
                }
            }
        }
        return "";
    }

    // As it is written, with its quotes or angle brackets.
    [[nodiscard]] std::string includedHeader() const {
        auto line = llvm::StringRef(text_).substr(startOfLine(place_.offset)).split('\n').first;
        auto header = line.drop_until([](char character) { return character == '<' || character == '"'; });
        auto end = header.find(header.starts_with("<") ? '>' : '"', 1);
        return header.substr(0, end == llvm::StringRef::npos ? end : end + 1).trim().str();
    }

    [[nodiscard]] unsigned startOfLine(unsigned offset) const {
        auto newline = llvm::StringRef(text_).substr(0, offset).rfind('\n');
        return newline == llvm::StringRef::npos ? 0 : static_cast<unsigned>(newline) + 1;
    }

    const Workspace &workspace_;
    const AcceptedRequest &request_;
    std::string text_;
    FileOverlay unedited_;
    FileOverlay overlay_;
    Names names_;
    FileOffset place_;
};

std::string describe(const Position &position) {
    return std::to_string(position.line) + ":" + std::to_string(position.column);
}

// The value with every `file` in it relative to the workspace root. Printing it sorts the keys.
llvm::json::Value replayable(const Workspace &workspace, const llvm::json::Value &value) {
    if (const auto *array = value.getAsArray()) {
        llvm::json::Array result;
        for (const auto &element : *array) {
            result.push_back(replayable(workspace, element));
        }
        return result;
    }
    if (const auto *object = value.getAsObject()) {
        llvm::json::Object result;
        for (const auto &[key, member] : *object) {
            auto file = llvm::StringRef(key) == "file" ? member.getAsString() : std::nullopt;
            result[key] = file ? llvm::json::Value(workspace.displayPath(workspace.absolutePath(*file)))
                               : replayable(workspace, member);
        }
        return result;
    }
    return value;
}

// Every trailer line: what to replay, and with which version of the tool.
std::string trailerOf(const Workspace &workspace, const AcceptedRequest &request) {
    std::string location = workspace.displayPath(request.file) + ":" + describe(request.at.start);
    if (request.refactoring.location == LocationKind::Range) {
        location += "-" + describe(request.at.end);
    }
    llvm::json::Object options = request.options;
    // The opt-in changes no edit, so whoever replays the refactoring gives it.
    options.erase("experimental");
    std::string json;
    if (!options.empty()) {
        json = " " + llvm::formatv("{0}", replayable(workspace, std::move(options))).str();
    }
    return "Refactor: " + request.refactoring.name + " cpp " + location + json + "\nRefactor-Tool: " + ToolName + " " +
           currentEnvironment().toolVersion;
}

std::string count(size_t number, const std::string &noun) {
    return std::to_string(number) + " " + noun + (number == 1 ? "" : "s");
}

} // namespace

CommitMessage commitMessageOf(const Workspace &workspace, const AcceptedRequest &request,
                              const RefactoringResult &result) {
    std::string change = request.refactoring.title;
    if (request.refactoring.name == "rename") {
        std::set<std::string> files;
        for (const auto &edit : result.edits) {
            files.insert(edit.file);
        }
        change += " across " + count(files.size(), "file") + " (" + count(result.edits.size(), "reference") + ")";
    }
    // No `allow…` option is relied on: `allowCallerInfoChanges`, the only one, changes nothing that this tool does.
    bool isProven = true;
    std::set<std::string> warned;
    for (const auto &warning : result.warnings) {
        if (warning.code == warning_codes::StringMatchesOldName) {
            isProven = false;
        } else if (warning.code != warning_codes::VisibleOutsideWorkspace) {
            continue;
        }
        warned.insert(warning.code);
    }
    auto warnings = "warned " + llvm::join(warned, ", ") + ".";
    std::string body =
        isProven ? "Behavior-preserving " + change + "." : change + ".\nBehavior may change: " + warnings;
    if (isProven && !warned.empty()) {
        body += "\nCode outside the workspace may be affected: " + warnings;
    }
    if (llvm::any_of(result.warnings,
                     [](const Warning &warning) { return warning.code == warning_codes::ToolMayReadComment; })) {
        body += std::string("\nOther tools may be affected: warned ") + warning_codes::ToolMayReadComment + ".";
    }
    std::string intention = changesCommentsOnly(request.refactoring) ? "c " : "r ";
    return CommitMessage{
        .subject = (isProven ? ". " : "! ") + intention + SubjectWriter(workspace, request, result).subject(),
        .body = std::move(body),
        .trailer = trailerOf(workspace, request),
    };
}

} // namespace riktig
