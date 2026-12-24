#include "RemoveUnusedInclude.h"

#include "FunctionRefactoring.h"
#include "RefusalCodes.h"
#include "SourceText.h"
#include "Support.h"
#include "Verification.h"

#include "clang/AST/Attr.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Lex/PreprocessingRecord.h"
#include "clang/Lex/Preprocessor.h"
#include "llvm/Support/Path.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

struct Problem {
    const char *code;
    std::string message;
};

// Standard headers that only declare types, functions and constants, so that dropping one changes nothing at run time.
// Every other header outside the workspace is refused: <iostream> and its relatives define objects that are
// initialized at startup, and nothing here can read what a header outside the workspace does.
const std::set<std::string> &standardHeadersWithoutSideEffects() {
    static const std::set<std::string> headers = {
        "cstddef",  "cstdint",  "climits",       "cfloat",   "limits",  "type_traits",
        "utility",  "tuple",    "array",         "vector",   "string",  "string_view",
        "map",      "set",      "unordered_map", "optional", "variant", "initializer_list",
        "stddef.h", "stdint.h", "limits.h",      "float.h",
    };
    return headers;
}

llvm::StringRef trimmed(llvm::StringRef text) { return text.trim(" \t\r"); }

bool isBlankOrCommentLine(llvm::StringRef line) {
    auto text = trimmed(line);
    return text.empty() || text.starts_with("//") || text.starts_with("/*") || text.starts_with("*");
}

// Why the line the cursor is on is not a plain #include directive that can be deleted as a whole line.
std::optional<Problem> problemWithDirectiveLine(llvm::StringRef line, bool previousLineContinues) {
    auto text = trimmed(line);
    if (text.empty()) {
        return Problem{
            .code = codes::NoSymbol,
            .message = "The cursor is on a blank line, not on an #include directive.",
        };
    }
    if (!text.starts_with("#")) {
        if (text.contains("#include") && text.contains("/*")) {
            return Problem{
                .code = codes::CommentWouldBeLost,
                .message = "A comment shares the line with the #include directive.",
            };
        }
        return Problem{.code = codes::NoSymbol, .message = "The cursor is not on an #include directive."};
    }
    if (previousLineContinues || text.ends_with("\\")) {
        return Problem{.code = codes::NotAnInclude, .message = "The directive continues over several lines."};
    }
    auto afterHash = text.drop_front(1).ltrim(" \t");
    auto word = afterHash.take_while([](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; });
    if (word == "include_next" || word == "import") {
        return Problem{
            .code = codes::NotAnInclude,
            .message = "#" + word.str() + " depends on where the including file was found.",
        };
    }
    if (word != "include") {
        return Problem{
            .code = codes::NotAnInclude,
            .message = "The cursor is on a #" + word.str() + " directive, not on an #include.",
        };
    }
    auto operand = afterHash.drop_front(word.size()).ltrim(" \t");
    if (operand.starts_with("//") || operand.starts_with("/*")) {
        return Problem{
            .code = codes::CommentWouldBeLost,
            .message = "A comment shares the line with the #include directive.",
        };
    }
    if (!operand.starts_with("\"") && !operand.starts_with("<")) {
        return Problem{.code = codes::MacroInvolved, .message = "The header name is produced by a macro."};
    }
    char closing = operand.front() == '"' ? '"' : '>';
    auto closingAt = operand.find(closing, 1);
    if (closingAt == llvm::StringRef::npos) {
        return Problem{.code = codes::NotAnInclude, .message = "The header name is not closed."};
    }
    auto rest = operand.substr(closingAt + 1).ltrim(" \t");
    if (rest.empty()) {
        return std::nullopt;
    }
    if (rest.starts_with("//") || rest.starts_with("/*")) {
        return Problem{
            .code = codes::CommentWouldBeLost,
            .message = "A comment shares the line with the #include directive.",
        };
    }
    return Problem{.code = codes::NotAnInclude, .message = "Other text shares the line with the #include directive."};
}

struct DirectiveLine {
    unsigned lineIndex;
    std::string word;
    std::string operand;
};

std::vector<std::string> linesOf(const std::string &text) {
    std::vector<std::string> lines;
    llvm::SmallVector<llvm::StringRef> parts;
    llvm::StringRef(text).split(parts, '\n');
    for (auto part : parts) {
        lines.push_back(part.str());
    }
    return lines;
}

std::vector<DirectiveLine> directiveLinesOf(const std::vector<std::string> &lines) {
    std::vector<DirectiveLine> directives;
    bool inBlockComment = false;
    for (unsigned index = 0; index < lines.size(); ++index) {
        llvm::StringRef line = lines[index];
        auto text = trimmed(line);
        if (!inBlockComment && text.starts_with("#")) {
            auto afterHash = text.drop_front(1).ltrim(" \t");
            auto word =
                afterHash.take_while([](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; });
            directives.push_back(
                {.lineIndex = index, .word = word.str(), .operand = trimmed(afterHash.drop_front(word.size())).str()});
        }
        auto open = line.rfind("/*");
        auto close = line.rfind("*/");
        if (open != llvm::StringRef::npos && (close == llvm::StringRef::npos || close < open)) {
            inBlockComment = true;
        } else if (close != llvm::StringRef::npos) {
            inBlockComment = false;
        }
    }
    return directives;
}

bool opensConditional(const std::string &word) { return word == "if" || word == "ifdef" || word == "ifndef"; }

// The index of the #endif that closes the conditional opened by directives[opening].
std::optional<size_t> matchingEndif(const std::vector<DirectiveLine> &directives, size_t opening) {
    int depth = 0;
    for (size_t index = opening; index < directives.size(); ++index) {
        if (opensConditional(directives[index].word)) {
            ++depth;
        } else if (directives[index].word == "endif" && --depth == 0) {
            return index;
        }
    }
    return std::nullopt;
}

// The #ifndef/#define pair around a whole header is not a conditional that another configuration could skip.
std::optional<size_t> includeGuardOpening(const std::vector<std::string> &lines,
                                          const std::vector<DirectiveLine> &directives) {
    if (directives.size() < 3 || directives[0].word != "ifndef" || directives[1].word != "define" ||
        directives[0].operand != directives[1].operand.substr(0, directives[1].operand.find_first_of(" \t("))) {
        return std::nullopt;
    }
    for (unsigned index = 0; index < directives[0].lineIndex; ++index) {
        if (!isBlankOrCommentLine(lines[index])) {
            return std::nullopt;
        }
    }
    auto closing = matchingEndif(directives, 0);
    if (!closing) {
        return std::nullopt;
    }
    for (unsigned index = directives[*closing].lineIndex + 1; index < lines.size(); ++index) {
        if (!isBlankOrCommentLine(lines[index])) {
            return std::nullopt;
        }
    }
    return *closing;
}

// True when a conditional-compilation directive encloses the line, ignoring the guard around a whole header.
bool isInsideConditionalRegion(const std::string &text, unsigned lineIndex) {
    auto lines = linesOf(text);
    auto directives = directiveLinesOf(lines);
    auto guardClosing = includeGuardOpening(lines, directives);
    int depth = 0;
    for (size_t index = 0; index < directives.size() && directives[index].lineIndex < lineIndex; ++index) {
        if (guardClosing && (index == 0 || index == *guardClosing)) {
            continue;
        }
        if (opensConditional(directives[index].word)) {
            ++depth;
        } else if (directives[index].word == "endif") {
            --depth;
        }
    }
    return depth > 0;
}

std::string absolutePathOf(const SourceManager &sourceManager, FileEntryRef entry) {
    llvm::SmallString<256> path(entry.getName());
    sourceManager.getFileManager().makeAbsolutePath(path);
    llvm::sys::path::remove_dots(path, true);
    return std::string(path);
}

struct Inclusion {
    FileOffset directive;
    std::string includedFile; // empty when the file was not found
    std::string spelling;
    InclusionDirective::InclusionKind kind;
    bool importedModule;
};

std::vector<Inclusion> inclusionsOf(ASTUnit &unit) {
    std::vector<Inclusion> result;
    auto *record = unit.getPreprocessor().getPreprocessingRecord();
    if (!record) {
        return result;
    }
    const auto &sourceManager = unit.getSourceManager();
    for (auto *entity : *record) {
        auto *directive = dyn_cast<InclusionDirective>(entity);
        if (!directive) {
            continue;
        }
        auto at = fileOffsetOf(sourceManager, directive->getSourceRange().getBegin());
        if (!at) {
            continue;
        }
        std::string included = directive->getFile() ? absolutePathOf(sourceManager, *directive->getFile()) : "";
        result.push_back({
            .directive = *at,
            .includedFile = included,
            .spelling = directive->getFileName().str(),
            .kind = directive->getKind(),
            .importedModule = directive->importedModule(),
        });
    }
    return result;
}

// The files the preprocessor actually entered, as opposed to those a guard or #pragma once skipped.
std::set<std::string> enteredFilesOf(ASTUnit &unit) {
    std::set<std::string> files;
    const auto &sourceManager = unit.getSourceManager();
    for (unsigned index = 1; index < sourceManager.local_sloc_entry_size(); ++index) {
        const auto &entry = sourceManager.getLocalSLocEntry(index);
        if (entry.isFile() && entry.getFile().getContentCache().OrigEntry) {
            files.insert(absolutePathOf(sourceManager, *entry.getFile().getContentCache().OrigEntry));
        }
    }
    return files;
}

// What one translation unit reaches through the directive being removed.
struct DirectiveReach {
    size_t unitIndex = 0;
    Inclusion directive;
    std::set<std::string> filesIncluded; // the included file and everything it includes, transitively
    std::vector<Inclusion> inclusions;   // every inclusion of the translation unit
};

DirectiveReach reachOf(size_t unitIndex, const Inclusion &directive, std::vector<Inclusion> inclusions) {
    DirectiveReach reach;
    reach.unitIndex = unitIndex;
    reach.directive = directive;
    std::map<std::string, std::vector<const Inclusion *>> includedBy;
    for (const auto &inclusion : inclusions) {
        includedBy[inclusion.directive.file].push_back(&inclusion);
    }
    std::vector<std::string> pending{directive.includedFile};
    reach.filesIncluded.insert(directive.includedFile);
    while (!pending.empty()) {
        auto file = pending.back();
        pending.pop_back();
        for (const auto *inclusion : includedBy[file]) {
            if (!inclusion->includedFile.empty() && reach.filesIncluded.insert(inclusion->includedFile).second) {
                pending.push_back(inclusion->includedFile);
            }
        }
    }
    reach.inclusions = std::move(inclusions);
    return reach;
}

bool isHarmlessStandardHeader(const std::string &spelling) {
    return standardHeadersWithoutSideEffects().contains(spelling);
}

// Every header outside the workspace that the removed directive pulls in, directly or through a workspace header,
// must be known to have no side effects.
std::optional<Problem> problemWithHeadersOutsideWorkspace(const Workspace &workspace, const DirectiveReach &reach) {
    auto check = [&](const Inclusion &inclusion) -> std::optional<Problem> {
        if (inclusion.includedFile.empty() || workspace.contains(inclusion.includedFile) ||
            isHarmlessStandardHeader(inclusion.spelling)) {
            return std::nullopt;
        }
        return Problem{
            .code = codes::IncludeHasSideEffects,
            .message = "<" + inclusion.spelling +
                       "> is outside the workspace and may define objects that run code at startup or macros "
                       "other code relies on, so removing it cannot be proven safe.",
        };
    };
    if (auto problem = check(reach.directive)) {
        return problem;
    }
    for (const auto &inclusion : reach.inclusions) {
        if (reach.filesIncluded.contains(inclusion.directive.file) && workspace.contains(inclusion.directive.file)) {
            if (inclusion.kind != InclusionDirective::Include) {
                return Problem{
                    .code = codes::IncludeHasSideEffects,
                    .message = "A header reached through the include uses #import or #include_next.",
                };
            }
            if (auto problem = check(inclusion)) {
                return problem;
            }
        }
    }
    return std::nullopt;
}

std::optional<std::string> sideEffectOf(const NamedDecl *declaration) {
    if (declaration->isImplicit()) {
        return std::nullopt;
    }
    for (const auto *attribute : declaration->attrs()) {
        switch (attribute->getKind()) {
        case attr::Constructor:
        case attr::Destructor:
        case attr::InitPriority:
        case attr::Used:
        case attr::Section:
        case attr::Weak:
        case attr::Alias:
            return "has an attribute that runs it at startup or exports it";
        default:
            break;
        }
    }
    if (isa<ClassTemplatePartialSpecializationDecl, VarTemplatePartialSpecializationDecl>(declaration)) {
        return "is a partial specialization, which changes how templates are instantiated elsewhere";
    }
    auto isSpecializationOrExplicitInstantiation = [](TemplateSpecializationKind kind) {
        return kind == TSK_ExplicitSpecialization || kind == TSK_ExplicitInstantiationDefinition;
    };
    if (const auto *specialization = dyn_cast<ClassTemplateSpecializationDecl>(declaration)) {
        if (isSpecializationOrExplicitInstantiation(specialization->getSpecializationKind())) {
            return "is an explicit specialization or instantiation, which changes how templates are instantiated "
                   "elsewhere";
        }
    }
    if (const auto *function = dyn_cast<FunctionDecl>(declaration)) {
        if (isSpecializationOrExplicitInstantiation(function->getTemplateSpecializationKind())) {
            return "is an explicit specialization or instantiation, which changes how templates are instantiated "
                   "elsewhere";
        }
        if (function->getTemplateSpecializationKind() == TSK_ImplicitInstantiation || function->isTemplated()) {
            return std::nullopt;
        }
        switch (function->getDeclName().getCXXOverloadedOperator()) {
        case OO_New:
        case OO_Delete:
        case OO_Array_New:
        case OO_Array_Delete:
            return "replaces a global allocation function";
        default:
            break;
        }
        if (function->isThisDeclarationADefinition() && !function->isDeleted() && !function->isDefaulted() &&
            !function->isInlined() && function->isExternallyVisible()) {
            return "is a definition with external linkage that other translation units may rely on";
        }
        return std::nullopt;
    }
    if (const auto *variable = dyn_cast<VarDecl>(declaration)) {
        if (variable->isLocalVarDeclOrParm() || variable->isTemplated()) {
            return std::nullopt;
        }
        auto kind = variable->getTemplateSpecializationKind();
        if (isSpecializationOrExplicitInstantiation(kind)) {
            return "is an explicit specialization or instantiation, which changes how templates are instantiated "
                   "elsewhere";
        }
        if (kind == TSK_ImplicitInstantiation || variable->isThisDeclarationADefinition() != VarDecl::Definition ||
            variable->isConstexpr()) {
            return std::nullopt;
        }
        if (variable->isExternallyVisible() && !variable->isInline()) {
            return "is a variable definition with external linkage that other translation units may rely on";
        }
        bool hasDynamicInitialization =
            variable->hasInit() && !variable->getInit()->isConstantInitializer(variable->getASTContext(),
                                                                               variable->getType()->isReferenceType());
        if (hasDynamicInitialization || variable->getType().isDestructedType()) {
            return "is an object that runs code when the program starts or ends";
        }
    }
    return std::nullopt;
}

// Preprocessor directives that change state later code can observe, which no re-parse of the usual names shows.
std::optional<std::string> directiveWithGlobalEffect(const std::string &text) {
    if (text.find("__COUNTER__") != std::string::npos) {
        return "uses __COUNTER__, so every later use would number differently";
    }
    auto lines = linesOf(text);
    for (const auto &directive : directiveLinesOf(lines)) {
        if (directive.word == "undef") {
            return "has an #undef";
        }
        if (directive.word == "line") {
            return "has a #line";
        }
        if (directive.word == "pragma" && directive.operand != "once") {
            return "has a #pragma " + directive.operand;
        }
    }
    return std::nullopt;
}

std::optional<Problem> problemWithSideEffectsOfWorkspaceFiles(const Workspace &workspace, const LoadedWorkspace &loaded,
                                                              const std::set<std::string> &files) {
    for (const auto &file : files) {
        if (!workspace.contains(file)) {
            continue;
        }
        auto text = workspace.read(file);
        if (!text) {
            llvm::consumeError(text.takeError());
            return Problem{
                .code = codes::IncludeHasSideEffects,
                .message = workspace.displayPath(file) + " cannot be read.",
            };
        }
        // `_Pragma` is a directive in the form of an operator, which a macro can expand to.
        bool usesPragmaOperator = llvm::any_of(loaded.units, [&](const TranslationUnitBindings &unit) {
            return unitCovers(unit, file) &&
                   codeReachesNames(unit.unit->getPreprocessor(), *text, {"_Pragma", "__pragma"});
        });
        if (usesPragmaOperator) {
            return Problem{
                .code = codes::IncludeHasSideEffects,
                .message = workspace.displayPath(file) + " has a _Pragma.",
            };
        }
        if (auto effect = directiveWithGlobalEffect(*text)) {
            return Problem{
                .code = codes::IncludeHasSideEffects,
                .message = workspace.displayPath(file) + " " + *effect + ".",
            };
        }
    }
    for (const auto &unit : loaded.units) {
        for (const auto *declaration : unit.declarations) {
            auto written =
                fileOffsetOf(declaration->getASTContext().getSourceManager(),
                             declaration->getASTContext().getSourceManager().getFileLoc(declaration->getLocation()));
            if (!written || !files.contains(written->file) || !workspace.contains(written->file)) {
                continue;
            }
            const auto &file = written->file;
            if (auto effect = sideEffectOf(declaration)) {
                return Problem{
                    .code = codes::IncludeHasSideEffects,
                    .message = "'" + declaration->getNameAsString() + "' in " + workspace.displayPath(file) + " " +
                               *effect + ".",
                };
            }
        }
    }
    return std::nullopt;
}

std::string nameBoundAt(const TranslationUnitBindings &unit, const BindingKey &key, const DeclIdentity &identity) {
    for (const auto *table : {&unit.namedAtToken, &unit.namedAtTokenInMacro}) {
        if (auto found = table->find(key.location); found != table->end()) {
            for (const auto *declaration : found->second) {
                if (identityOf(declaration) == identity) {
                    return declaration->getQualifiedNameAsString();
                }
            }
        }
    }
    return identity.tag;
}

using RangeTable = std::map<std::string, std::vector<std::pair<unsigned, unsigned>>>;

std::optional<std::string> fileWithDifferentRanges(const RangeTable &before, const RangeTable &after,
                                                   const EditMap &edits, const std::set<std::string> &droppedFiles) {
    RangeTable expected;
    RangeTable actual;
    for (const auto &[file, ranges] : before) {
        if (droppedFiles.contains(file)) {
            continue;
        }
        for (const auto &[begin, end] : ranges) {
            expected[file].emplace_back(edits.mapOffset(file, begin), edits.mapOffset(file, end));
        }
    }
    for (const auto &[file, ranges] : after) {
        if (!droppedFiles.contains(file)) {
            actual[file] = ranges;
        }
    }
    for (auto *table : {&expected, &actual}) {
        for (auto &[file, ranges] : *table) {
            std::ranges::sort(ranges);
        }
    }
    for (const auto &[file, ranges] : expected) {
        if (!actual.contains(file) || actual[file] != ranges) {
            return file;
        }
    }
    for (const auto &[file, ranges] : actual) {
        if (!expected.contains(file)) {
            return file;
        }
    }
    return std::nullopt;
}

bool laterTextShiftsWithLineNumbers(ASTUnit &unit, const std::string &laterText) {
    return textUsesLineOrCounterMacros(unit.getPreprocessor(), laterText) ||
           laterText.find("source_location") != std::string::npos ||
           laterText.find("__builtin_LINE") != std::string::npos;
}

} // namespace

RefactoringResult removeUnusedInclude(const Workspace &workspace, const RemoveUnusedIncludeRequest &request) {
    if (!request.experimental) {
        return RefactoringResult::refused(workspace.root(), experimentalRefusal());
    }
    auto refuse = [&](RefusalReason reason) { return RefactoringResult::refused(workspace.root(), std::move(reason)); };
    auto file = workspace.absolutePath(request.file);
    auto textOrError = workspace.read(file);
    if (!textOrError) {
        llvm::consumeError(textOrError.takeError());
        return refuse(makeRefusal(codes::InvalidLocation, "Cannot read " + request.file + "."));
    }
    const std::string &text = *textOrError;
    auto cursor = offsetOfPosition(text, request.at);
    if (!cursor || !workspace.contains(file)) {
        return refuse(makeRefusal(codes::InvalidLocation, "The position is not inside a file of the workspace."));
    }
    unsigned lineStart = startOfLine(text, *cursor);
    unsigned lineEnd = endOfLine(text, *cursor);
    auto lineRange = rangeOf(workspace, FileOffset{.file = file, .offset = lineStart}, lineEnd - lineStart);
    auto refuseWith = [&](const Problem &problem) {
        return refuse(makeRefusal(problem.code, problem.message, lineRange));
    };

    bool previousLineContinues = lineStart >= 2 && text[lineStart - 2] == '\\';
    if (auto problem =
            problemWithDirectiveLine(llvm::StringRef(text).slice(lineStart, lineEnd), previousLineContinues)) {
        return refuseWith(*problem);
    }
    EditMap edits;
    unsigned removedEnd = lineEnd < text.size() ? lineEnd + 1 : lineEnd;
    edits.add(file, Replacement{.offset = lineStart, .length = removedEnd - lineStart, .newText = ""});
    if (request.naive) {
        return RefactoringResult::success(workspace.root(), protocolEdits(workspace, edits));
    }

    unsigned lineIndex = static_cast<unsigned>(std::count(text.begin(), text.begin() + lineStart, '\n'));
    if (isInsideConditionalRegion(text, lineIndex)) {
        return refuseWith({
            .code = codes::PreprocessorRegion,
            .message = "The directive is inside conditional compilation; another configuration may need it.",
        });
    }

    LoadedWorkspace loaded;
    if (auto refusal = loadWorkspace(workspace, loaded)) {
        return refuse(*refusal);
    }
    std::vector<DirectiveReach> reaches;
    for (size_t index = 0; index < loaded.units.size(); ++index) {
        auto inclusions = inclusionsOf(*loaded.units[index].unit);
        for (const auto &inclusion : inclusions) {
            if (inclusion.directive.file != file || inclusion.directive.offset < lineStart ||
                inclusion.directive.offset > lineEnd) {
                continue;
            }
            if (inclusion.kind != InclusionDirective::Include || inclusion.importedModule) {
                return refuseWith({.code = codes::NotAnInclude, .message = "Only a plain #include can be removed."});
            }
            if (inclusion.includedFile.empty()) {
                return refuseWith({.code = codes::InvalidLocation, .message = "The included file cannot be resolved."});
            }
            reaches.push_back(reachOf(index, inclusion, inclusions));
            break;
        }
    }
    if (reaches.empty()) {
        return refuseWith({
            .code = codes::InvalidLocation,
            .message = "No translation unit of the workspace processes this directive.",
        });
    }
    std::set<std::string> filesIncluded;
    for (const auto &reach : reaches) {
        filesIncluded.insert(reach.filesIncluded.begin(), reach.filesIncluded.end());
    }

    auto overlay = applyEdits(workspace, edits);
    auto parsedAfter = parse(workspace, overlay);
    auto after = collectBindings(workspace, parsedAfter);
    std::map<std::string, const TranslationUnitBindings *> afterByMainFile;
    std::map<std::string, std::set<std::string>> enteredAfterByMainFile;
    std::set<std::string> enteredAfter;
    for (auto &unit : after) {
        afterByMainFile[unit.mainFile] = &unit;
        auto entered = enteredFilesOf(*unit.unit);
        enteredAfter.insert(entered.begin(), entered.end());
        enteredAfterByMainFile[unit.mainFile] = std::move(entered);
    }
    std::set<std::string> droppedFiles;
    for (const auto &included : filesIncluded) {
        if (!enteredAfter.contains(included)) {
            droppedFiles.insert(included);
        }
    }

    // A name declared by something this include provides, which no other include provides.
    for (const auto &unit : loaded.units) {
        const auto &enteredInUnit = enteredAfterByMainFile[unit.mainFile];
        for (const auto &[key, identities] : unit.bindings) {
            if (!workspace.contains(key.location.file) || filesIncluded.contains(key.location.file)) {
                continue;
            }
            for (const auto &identity : identities) {
                if (filesIncluded.contains(identity.location.file) && !enteredInUnit.contains(identity.location.file)) {
                    return refuse(makeRefusal(codes::NameIsUsed,
                                              "'" + nameBoundAt(unit, key, identity) + "' declared in " +
                                                  workspace.displayPath(identity.location.file) +
                                                  " is used here, and nothing else provides it.",
                                              rangeOf(workspace, key.location)));
                }
            }
        }
    }

    for (const auto &reach : reaches) {
        if (auto problem = problemWithHeadersOutsideWorkspace(workspace, reach)) {
            return refuseWith(*problem);
        }
    }
    if (auto problem = problemWithSideEffectsOfWorkspaceFiles(workspace, loaded, filesIncluded)) {
        return refuseWith(*problem);
    }
    auto laterText = text.substr(lineEnd);
    if (laterTextShiftsWithLineNumbers(*loaded.units[reaches.front().unitIndex].unit, laterText)) {
        return refuseWith({
            .code = codes::MacroInvolved,
            .message = "Later code uses __LINE__, __COUNTER__ or source_location, which change when a line is "
                       "removed.",
        });
    }

    for (const auto &before : loaded.units) {
        auto counterpart = afterByMainFile.find(before.mainFile);
        if (counterpart == afterByMainFile.end()) {
            continue;
        }
        for (auto member : {&TranslationUnitBindings::macroExpansionRanges, &TranslationUnitBindings::skippedRanges}) {
            if (auto changedFile =
                    fileWithDifferentRanges(before.*member, counterpart->second->*member, edits, droppedFiles)) {
                return refuseWith({
                    .code = codes::IncludeHasSideEffects,
                    .message = "Without it, a macro expands differently or a conditional branch is compiled "
                               "differently in " +
                               workspace.displayPath(*changedFile) + ".",
                });
            }
        }
    }

    if (!parsedAfter.parsedEveryTranslationUnit || !parsedAfter.errors.empty()) {
        std::string firstError =
            parsedAfter.errors.empty() ? "a translation unit could not be parsed" : parsedAfter.errors[0];
        return refuseWith({
            .code = codes::WouldIntroduceErrors,
            .message = "Without the include, the code would not compile: " + firstError + ".",
        });
    }

    BindingExpectations expectations;
    expectations.isDropped = [&](const BindingKey &key, const DeclIdentity &) {
        return droppedFiles.contains(key.location.file);
    };
    // Outside the workspace, bindings are recorded only in template instantiations. One in a header that the include
    // reaches, which the checks above know to be harmless, may be instantiated only for the code the include brings,
    // and then disappear with it, though another include keeps the header itself, as standard libraries' internal
    // headers are kept.
    expectations.mayDisappear = [&](const BindingKey &key) {
        return !workspace.contains(key.location.file) && filesIncluded.contains(key.location.file);
    };
    if (auto difference = compareBindings(loaded.units, after, edits, expectations)) {
        return refuse(
            makeRefusal(codes::BindingWouldChange,
                        "Without the include, a name would bind differently: " + difference->description + ".",
                        rangeOf(workspace, edits.unmap(difference->location))));
    }
    return RefactoringResult::success(workspace.root(), protocolEdits(workspace, edits));
}

} // namespace riktig
