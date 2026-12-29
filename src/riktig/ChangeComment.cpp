#include "ChangeComment.h"

#include "CommentEdit.h"
#include "CommentsOfTools.h"
#include "Contexts.h"
#include "FunctionRefactoring.h"
#include "RefusalCodes.h"
#include "Results.h"
#include "SourceText.h"

#include "clang/Basic/CharInfo.h"
#include "clang/Lex/Preprocessor.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/Path.h"

#include <map>

namespace riktig {

namespace codes = refusal_codes;

namespace {

bool isAscii(llvm::StringRef text) {
    return llvm::all_of(text, [](char character) { return static_cast<unsigned char>(character) < 0x80; });
}

// Whether the compiler can read the bytes of a file as another encoding than UTF-8, in which a character can end in
// the byte of a backslash, or take in the line break after it.
bool canReadAnotherEncoding(const CompilationContext &context, llvm::StringRef text) {
    const auto &arguments = context.command.CommandLine;
    bool isMsvc = !arguments.empty() && llvm::sys::path::stem(arguments.front()).equals_insensitive("cl");
    bool isGivenAsUtf8 = false;
    for (llvm::StringRef argument : arguments) {
        if (argument.consume_front("-finput-charset=") || argument.consume_front("/source-charset:") ||
            argument.consume_front("-source-charset:")) {
            if (!argument.equals_insensitive("utf-8")) {
                return true;
            }
            isGivenAsUtf8 = true;
        }
        isGivenAsUtf8 = isGivenAsUtf8 || argument == "/utf-8" || argument == "-utf-8";
    }
    return isMsvc && !isGivenAsUtf8 && !text.starts_with("\xEF\xBB\xBF");
}

class CommentChange {
  public:
    CommentChange(const Workspace &workspace, const CommentRequest &request, std::optional<std::string> newText)
        : workspace_(workspace), request_(request), newText_(std::move(newText)),
          file_(workspace.absolutePath(request.file)) {}

    RefactoringResult run() {
        if (!request_.experimental) {
            return refuse(experimentalRefusal());
        }
        auto text = workspace_.read(file_);
        if (!text) {
            llvm::consumeError(text.takeError());
            return refuse(makeRefusal(codes::InvalidLocation, "Cannot read " + request_.file + "."));
        }
        text_ = std::move(*text);
        auto begin = offsetOfPosition(text_, request_.from);
        auto end = offsetOfPosition(text_, request_.to);
        if (!begin || !end || *end < *begin || !workspace_.contains(file_)) {
            return refuse(makeRefusal(codes::InvalidLocation, "The range is not inside a file of the workspace."));
        }
        if (request_.naive) {
            return success(*begin, *end, newText_.value_or(""));
        }
        if (auto refusal = loadWorkspace(workspace_, loaded_)) {
            return refuse(*refusal);
        }
        for (const auto &unit : loaded_.units) {
            if (unit.inclusions.contains(file_)) {
                units_.push_back(&unit);
            }
        }
        if (units_.empty()) {
            return refuse(makeRefusal(codes::InvalidLocation,
                                      "No translation unit in compile_commands.json reads " + request_.file + "."));
        }
        if (auto refusal = checkCompiledAsCPlusPlus(workspace_, loaded_.units, {file_})) {
            return refuse(*refusal);
        }
        return plan({.begin = *begin, .end = *end});
    }

  private:
    [[nodiscard]] RefactoringResult refuse(RefusalReason reason) const {
        return RefactoringResult::refused(workspace_.root(), std::move(reason));
    }

    RefactoringResult plan(TextSpan selection) {
        FileOfComment file{
            .text = text_,
            .languages = {},
            .canBeMacro = [this](llvm::StringRef name) { return canBeMacro(name); },
        };
        for (const auto *unit : units_) {
            file.languages.push_back(unit->unit->getLangOpts());
        }
        auto [edit, refusal] = planCommentEdit(file, selection, newText_);
        if (refusal) {
            auto place =
                refusal->comment ? TextSpan{.begin = refusal->comment->begin, .end = refusal->comment->end} : selection;
            return refuse(makeRefusal(refusal->code, refusal->message, rangeOfSpan(place), refusal->suggestion));
        }
        if (auto problem = verify(*edit)) {
            return refuse(*problem);
        }
        auto result = success(edit->span.begin, edit->span.end, edit->newText);
        addWarning(result, "old", edit->old.textIn(text_), edit->old);
        if (edit->writesComment) {
            addWarning(result, "new", edit->newText, edit->old);
        }
        return result;
    }

    [[nodiscard]] std::optional<RefusalReason> verify(const CommentEdit &edit) const {
        auto refuseEdit = [&](const char *code, std::string message, std::string suggestion = {}) {
            return makeRefusal(code, std::move(message), rangeOfSpan({.begin = edit.old.begin, .end = edit.old.end}),
                               std::move(suggestion));
        };
        if (llvm::none_of(units_, [&](const auto *unit) { return compiles(*unit, edit.old); })) {
            return refuseEdit(codes::PreprocessorRegion,
                              "Conditional compilation skips the comment in every translation unit of "
                              "compile_commands.json, so the tool can't check the edit.",
                              "Give a compile_commands.json of a configuration that compiles the code around it.");
        }
        if (!isAscii(edit.newText)) {
            bool canBeMisread = !llvm::json::isUTF8(text_) || llvm::any_of(units_, [&](const auto *unit) {
                return canReadAnotherEncoding(workspace_.contexts()[unit->contextIndex], text_);
            });
            if (canBeMisread) {
                return refuseEdit(codes::CodeWouldChange,
                                  "The compiler can read the file in another encoding than UTF-8, in which the new "
                                  "comment could go on in the next line.",
                                  "Use only ASCII characters in the new comment.");
            }
        }
        const FileOverlay overlay{{file_, edit.fileText}};
        for (const auto *unit : units_) {
            auto before = hashOfPreprocessedTokens(workspace_, unit->contextIndex, {});
            if (!before || before != hashOfPreprocessedTokens(workspace_, unit->contextIndex, overlay)) {
                return refuseEdit(codes::CodeWouldChange, "After preprocessing, `" +
                                                              workspace_.displayPath(unit->mainFile) +
                                                              "` would have other code.");
            }
        }
        auto after = parse(workspace_, overlay);
        if (!after.parsedEveryTranslationUnit || !after.errors.empty()) {
            return refuseEdit(codes::WouldIntroduceErrors,
                              "After the edit, the code would not compile: " +
                                  (after.errors.empty() ? "a translation unit could not be parsed" : after.errors[0]) +
                                  ".");
        }
        return std::nullopt;
    }

    // Whether the translation unit compiles the code around the comment, at least once.
    [[nodiscard]] bool compiles(const TranslationUnitBindings &unit, const WholeComment &comment) const {
        // The preprocessor also reads the line of a directive such as `#else` from which it skips.
        auto lineStart = SourceLines(text_).start(comment.firstLine);
        auto directive = lineStart + llvm::StringRef(text_).substr(lineStart).find_first_not_of(" \t");
        return llvm::any_of(unit.inclusions.at(file_), [&](const auto &skippedRanges) {
            return llvm::none_of(skippedRanges, [&](const auto &skipped) {
                return skipped.first <= comment.begin && comment.begin < skipped.second && skipped.first != directive;
            });
        });
    }

    bool canBeMacro(llvm::StringRef name) {
        auto [known, isNew] = macros_.try_emplace(name.str(), false);
        if (isNew) {
            known->second = isMacroInAUnit(name) || isDefinedInAFile(name);
        }
        return known->second;
    }

    [[nodiscard]] bool isMacroInAUnit(llvm::StringRef name) const {
        return llvm::any_of(units_, [&](const auto *unit) {
            auto &identifiers = unit->unit->getPreprocessor().getIdentifierTable();
            auto found = identifiers.find(name);
            return found != identifiers.end() && found->second->hadMacroDefinition();
        });
    }

    // Also where the configuration leaves the definition out.
    [[nodiscard]] bool isDefinedInAFile(llvm::StringRef name) const {
        return llvm::any_of(workspace_.filesRead(), [&](const std::string &path) {
            auto text = workspace_.read(path);
            if (!text) {
                llvm::consumeError(text.takeError());
                return true;
            }
            for (size_t at = text->find(name); at != std::string::npos; at = text->find(name, at + 1)) {
                auto before = llvm::StringRef(*text).take_front(at);
                bool endsHere = at + name.size() == text->size() ||
                                !clang::isAsciiIdentifierContinue((*text)[at + name.size()], /*AllowDollar=*/true);
                if (endsHere && before.rtrim(" \t").ends_with("define") && !before.ends_with("define")) {
                    return true;
                }
            }
            return false;
        });
    }

    [[nodiscard]] RefactoringResult success(unsigned begin, unsigned end, const std::string &newText) const {
        EditMap edits;
        edits.add(file_, Replacement{.offset = begin, .length = end - begin, .newText = newText});
        return RefactoringResult::success(workspace_.root(), protocolEdits(workspace_, edits));
    }

    void addWarning(RefactoringResult &result, const std::string &which, llvm::StringRef comment,
                    const WholeComment &place) const {
        if (auto tool = toolThatReads(comment)) {
            result.warnings.push_back(Warning{
                .code = warning_codes::ToolMayReadComment,
                .message = "The " + which + " comment is one that " + *tool +
                           " may read: " + comment.split('\n').first.rtrim("\r").str(),
                .location = rangeOfSpan({.begin = place.begin, .end = place.end}),
            });
        }
    }

    [[nodiscard]] std::optional<FileRange> rangeOfSpan(TextSpan span) const {
        return rangeOf(workspace_, FileOffset{.file = file_, .offset = span.begin}, span.end - span.begin);
    }

    const Workspace &workspace_;
    const CommentRequest &request_;
    std::optional<std::string> newText_;
    std::string file_;
    std::string text_;
    LoadedWorkspace loaded_;
    std::vector<const TranslationUnitBindings *> units_; // those that include the file
    std::map<std::string, bool> macros_;
};

} // namespace

RefactoringResult changeComment(const Workspace &workspace, const CommentRequest &request) {
    return CommentChange(workspace, request, request.newText).run();
}

RefactoringResult removeComment(const Workspace &workspace, const CommentRequest &request) {
    return CommentChange(workspace, request, std::nullopt).run();
}

} // namespace riktig
