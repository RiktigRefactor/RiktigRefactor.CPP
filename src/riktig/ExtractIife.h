#pragma once

#include "EditMap.h"
#include "SelectionAnalysis.h"

namespace riktig {

struct ExtractIifeRequest {
    std::string file; // relative to the workspace root, or absolute
    Position from;
    Position to;               // exclusive
    bool experimental = false; // the caller opts in to a refactoring that is still experimental
};

RefactoringResult extractIife(const Workspace &workspace, const ExtractIifeRequest &request);

// The steps of Extract Non-capturing Lambda / IIFE, exposed so the tests' deliberately naive implementation can skip
// the checks.
class IifePlanner : public SelectionAnalysis {
  public:
    IifePlanner(const Workspace &workspace, const ExtractIifeRequest &request);

    void checkResultType();
    // Refuses a selection that could be evaluated at compile time when the lambda might not be.
    void checkConstantEvaluation();
    std::optional<RefusalReason> writeEdits();
    std::optional<RefusalReason> verify();

    [[nodiscard]] const EditMap &edits() const { return edits_; }

  private:
    EditMap edits_;
    unsigned headerLength_ = 0;
    unsigned lambdaOffsetInHeader_ = 0;
    unsigned footerLength_ = 0;
    // After `[`, as in a subscript, the lambda's `[` would begin an attribute, so the call is parenthesized.
    bool parenthesized_ = false;
    bool mustBeConstexpr_ = false;
};

} // namespace riktig
