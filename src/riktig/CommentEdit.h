#pragma once

#include "WholeComments.h"

#include "clang/Basic/LangOptions.h"
#include "llvm/ADT/StringRef.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace riktig {

// An edit of one comment that leaves the code of the file as it is in every configuration, or the reason not to make
// it. It depends only on the text of the file.
struct CommentEdit {
    WholeComment old;
    TextSpan span;
    std::string newText;
    std::string fileText; // after the edit
    bool writesComment = false;
};

struct CommentRefusal {
    const char *code = nullptr;
    std::string message;
    std::string suggestion;
    std::optional<WholeComment> comment;
};

struct CommentPlan {
    std::optional<CommentEdit> edit;
    std::optional<CommentRefusal> refusal;
};

struct FileOfComment {
    llvm::StringRef text;
    // How the translation units that include the file read it.
    std::vector<clang::LangOptions> languages;
    // Whether a name can be that of a macro, also in another configuration.
    std::function<bool(llvm::StringRef name)> canBeMacro;
};

// Without `newText`, the comment is deleted.
CommentPlan planCommentEdit(const FileOfComment &file, TextSpan selection, const std::optional<std::string> &newText);

} // namespace riktig
