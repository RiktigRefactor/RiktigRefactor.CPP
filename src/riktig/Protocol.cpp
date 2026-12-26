#include "Protocol.h"

namespace riktig {

RefactoringResult RefactoringResult::refused(std::string workspaceRoot, RefusalReason reason) {
    RefactoringResult result;
    result.workspaceRoot = std::move(workspaceRoot);
    result.reasons.push_back(std::move(reason));
    return result;
}

RefactoringResult RefactoringResult::success(std::string workspaceRoot, std::vector<TextEdit> edits) {
    RefactoringResult result;
    result.succeeded = true;
    result.workspaceRoot = std::move(workspaceRoot);
    result.edits = std::move(edits);
    return result;
}

static llvm::json::Value toJson(const Position &position) {
    return llvm::json::Object{{.K = "line", .V = position.line}, {.K = "column", .V = position.column}};
}

static llvm::json::Value toJson(const FileRange &range) {
    return llvm::json::Object{
        {.K = "file", .V = llvm::json::fixUTF8(range.file)},
        {.K = "start", .V = toJson(range.start)},
        {.K = "end", .V = toJson(range.end)},
    };
}

llvm::json::Value toJson(const RefactoringResult &result) {
    llvm::json::Object object{
        {.K = "status", .V = result.succeeded ? "success" : "refused"},
        {.K = "workspaceRoot", .V = result.workspaceRoot},
    };
    if (result.succeeded) {
        llvm::json::Array edits;
        for (const auto &edit : result.edits) {
            edits.push_back(llvm::json::Object{
                {.K = "file", .V = llvm::json::fixUTF8(edit.file)},
                {.K = "start", .V = toJson(edit.start)},
                {.K = "end", .V = toJson(edit.end)},
                {.K = "newText", .V = llvm::json::fixUTF8(edit.newText)},
            });
        }
        object["edits"] = std::move(edits);
        llvm::json::Array warnings;
        for (const auto &warning : result.warnings) {
            llvm::json::Object entry{
                {.K = "code", .V = warning.code},
                {.K = "message", .V = llvm::json::fixUTF8(warning.message)},
            };
            if (warning.location) {
                entry["location"] = toJson(*warning.location);
            }
            warnings.push_back(std::move(entry));
        }
        object["warnings"] = std::move(warnings);
        if (result.commit) {
            object["commit"] = llvm::json::Object{
                {.K = "subject", .V = llvm::json::fixUTF8(result.commit->subject)},
                {.K = "body", .V = llvm::json::fixUTF8(result.commit->body)},
                {.K = "trailer", .V = llvm::json::fixUTF8(result.commit->trailer)},
            };
        }
    } else {
        llvm::json::Array reasons;
        for (const auto &reason : result.reasons) {
            llvm::json::Object entry{
                {.K = "code", .V = reason.code},
                {.K = "message", .V = llvm::json::fixUTF8(reason.message)},
            };
            if (reason.location) {
                entry["location"] = toJson(*reason.location);
            }
            if (!reason.suggestion.empty()) {
                entry["suggestion"] = llvm::json::fixUTF8(reason.suggestion);
            }
            reasons.push_back(std::move(entry));
        }
        object["reasons"] = std::move(reasons);
    }
    return object;
}

} // namespace riktig
