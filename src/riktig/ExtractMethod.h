#pragma once

#include "FunctionRefactoring.h"
#include "SelectionAnalysis.h"

#include "clang/AST/DeclCXX.h"

#include <optional>
#include <string>
#include <vector>

namespace riktig {

struct ExtractMethodRequest {
    std::string file; // relative to the workspace root, or absolute
    Position from;
    Position to; // exclusive
    std::string newName;
    bool experimental = false; // the caller opts in to a refactoring that is still experimental
};

RefactoringResult extractMethod(const Workspace &workspace, const ExtractMethodRequest &request);

// The steps of Extract Method, exposed so the tests' deliberately naive implementation can skip the checks.
// The selection's own preconditions and its parameters are those of Extract Non-capturing Lambda / IIFE.
class MethodPlanner : public SelectionAnalysis {
  public:
    MethodPlanner(const Workspace &workspace, const ExtractMethodRequest &request);

    // Finds the function the selection is in, decides what kind of function the new one is and where it goes, and
    // records every precondition that the new place breaks.
    std::optional<RefusalReason> findNewHome();
    // Refuses a name that is declared or used where the new function is visible, or that has a role by convention.
    std::optional<RefusalReason> checkName();
    std::optional<RefusalReason> writeEdits();
    std::optional<RefusalReason> verify();
    // True when the last verify failed only because the new function is constexpr, and the enclosing lambda means the
    // same when it is not; the next writeEdits then leaves constexpr out.
    bool dropConstexprThatCanNeverBeUsed();

    [[nodiscard]] const EditMap &edits() const { return plan_->edits(); }

  private:
    enum class Form { FreeFunction, MemberDefinedInClass, MemberDefinedOutOfClass };

    struct NewFunction {
        const clang::FunctionDecl *definition = nullptr;
        std::vector<const clang::CallExpr *> callsAtCallOffset;
    };

    [[nodiscard]] std::optional<FileRange> selectionRange() const;
    std::optional<RefusalReason> placeDefinition();
    std::optional<RefusalReason> placeMemberDeclaration();
    void decideReturnType();
    void decideConstexpr();
    void refuseConstantEvaluation(const std::string &why);
    [[nodiscard]] std::string constantEvaluationWouldBeLost(const std::string &why) const;
    [[nodiscard]] NewFunction findNewFunction(const TranslationUnitBindings &unit) const;
    std::optional<RefusalReason> checkConstexprCanBeUsed(const TranslationUnitList &after);
    // `auto` and `decltype(auto)` return types need C++14.
    void checkReturnTypeCanBeDeduced();
    [[nodiscard]] std::string returnTypeBeforeName() const {
        return returnType_ + (returnType_.ends_with('*') || returnType_.ends_with('&') ? "" : " ");
    }
    void checkNewPlaceKeepsMeaning();
    [[nodiscard]] bool isInsertedOutsideTheCopy(const FileOffset &after) const;

    std::string newName_;
    const clang::FunctionDecl *function_ = nullptr;           // the definition whose body holds the selection
    std::vector<const clang::LambdaExpr *> enclosingLambdas_; // innermost first
    const clang::CXXRecordDecl *class_ = nullptr;             // the class of the new member function
    Form form_ = Form::FreeFunction;
    bool isStatic_ = true;
    bool isInline_ = false;
    std::string constexprKeyword_;      // "", "constexpr " or "consteval "
    std::string qualifiers_;            // such as " const"
    std::string qualifierInDefinition_; // such as "Order::"
    std::string returnType_;
    std::string trailingReturnType_; // such as " -> int (&)[3]", when returnType_ is "auto"

    unsigned functionBegin_ = 0;
    unsigned insertAt_ = 0;
    std::string functionIndentation_;
    std::string indentationUnit_;
    std::string textBeforeDefinition_; // such as "private:\n"
    std::string textAfterDefinition_;  // such as "public:\n"
    std::string declarationFile_;
    unsigned declarationAt_ = 0;
    std::string textBeforeDeclaration_;
    std::string declarationIndentation_;

    std::optional<EditPlan> plan_;
    std::string definitionText_;
    std::string declarationText_;
    std::string callText_;
    unsigned callOffsetInCallText_ = 0;
    unsigned nameOffsetInDefinition_ = 0;
    unsigned copyOffsetInDefinition_ = 0;
    unsigned copyLength_ = 0;
    bool canDropConstexpr_ = false;
};

} // namespace riktig
