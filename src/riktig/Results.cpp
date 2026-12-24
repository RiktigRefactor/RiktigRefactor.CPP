#include "Results.h"

#include "RawTokens.h"
#include "RefusalCodes.h"
#include "SourceText.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/raw_ostream.h"

namespace riktig {

RefusalReason makeRefusal(const char *code, std::string message, std::optional<FileRange> location,
                          std::string suggestion) {
    return RefusalReason{
        .code = code,
        .message = std::move(message),
        .location = std::move(location),
        .suggestion = std::move(suggestion),
    };
}

RefusalReason experimentalRefusal() {
    return makeRefusal(refusal_codes::ExperimentalRefactoring,
                       "This refactoring is experimental: it might change behavior in cases that nobody has found yet.",
                       std::nullopt, "Set the option `experimental` to true to run it anyway.");
}

std::optional<FileRange> rangeOf(const Workspace &workspace, const FileOffset &location, unsigned length,
                                 const FileOverlay &overlay) {
    auto text = workspace.read(location.file, overlay);
    if (!text) {
        llvm::consumeError(text.takeError());
        return std::nullopt;
    }
    return FileRange{
        .file = workspace.displayPath(location.file),
        .start = positionOfOffset(*text, location.offset),
        .end = positionOfOffset(*text, location.offset + length),
    };
}

FileOverlay applyEdits(const Workspace &workspace, const EditMap &edits) {
    FileOverlay overlay;
    for (const auto &[file, replacements] : edits.replacements()) {
        auto original = workspace.read(file);
        if (!original) {
            llvm::consumeError(original.takeError());
            continue;
        }
        overlay[file] = edits.apply(file, *original);
    }
    return overlay;
}

std::vector<TextEdit> protocolEdits(const Workspace &workspace, const EditMap &edits) {
    std::vector<TextEdit> result;
    for (const auto &[file, replacements] : edits.replacements()) {
        auto original = workspace.read(file);
        if (!original) {
            llvm::consumeError(original.takeError());
            continue;
        }
        for (const auto &replacement : replacements) {
            TextEdit edit;
            edit.file = workspace.displayPath(file);
            edit.startOffset = replacement.offset;
            edit.endOffset = replacement.offset + replacement.length;
            edit.newText = replacement.newText;
            edit.start = positionOfOffset(*original, edit.startOffset);
            edit.end = positionOfOffset(*original, edit.endOffset);
            result.push_back(std::move(edit));
        }
    }
    return result;
}

RefactoringResult successWith(const Workspace &workspace, const EditMap &edits) {
    auto result = RefactoringResult::success(workspace.root(), protocolEdits(workspace, edits));
    auto isWritten = [&](llvm::StringRef comment) {
        for (const auto &[file, replacements] : edits.replacements()) {
            for (const auto &replacement : replacements) {
                if (llvm::StringRef(replacement.newText).contains(comment)) {
                    return true;
                }
            }
        }
        return false;
    };
    for (const auto &[file, replacements] : edits.replacements()) {
        auto text = workspace.read(file);
        if (!text) {
            llvm::consumeError(text.takeError());
            continue;
        }
        // Comments with only whitespace between them are one.
        std::optional<CommentRange> lost;
        auto report = [&] {
            if (lost) {
                result.warnings.push_back(Warning{
                    .code = warning_codes::CommentLost,
                    .message = "The comment here is dropped.",
                    .location =
                        rangeOf(workspace, FileOffset{.file = file, .offset = lost->begin}, lost->end - lost->begin),
                });
            }
            lost.reset();
        };
        for (const auto &comment : commentsIn(*text)) {
            bool isDeleted = llvm::any_of(replacements, [&](const Replacement &replacement) {
                return replacement.offset <= comment.begin && comment.end <= replacement.offset + replacement.length;
            });
            if (!isDeleted || isWritten(llvm::StringRef(*text).slice(comment.begin, comment.end))) {
                continue;
            }
            if (lost && llvm::StringRef(*text).slice(lost->end, comment.begin).trim().empty()) {
                lost->end = comment.end;
                continue;
            }
            report();
            lost = comment;
        }
        report();
    }
    return result;
}

} // namespace riktig
