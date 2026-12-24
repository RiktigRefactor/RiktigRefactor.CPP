#pragma once

#include "FunctionRefactoring.h"
#include "Protocol.h"
#include "Results.h"
#include "Workspace.h"

#include "clang/AST/Decl.h"

#include <optional>
#include <set>
#include <string>
#include <vector>

namespace riktig {

struct ExtractObjectFromArgumentsRequest {
    std::string file; // relative to the workspace root, or absolute
    Position at;
    std::vector<std::string> parameters;
    std::string typeName;
    std::string parameterName; // empty for the type's name in lowerCamelCase
    bool experimental = false; // the caller opts in to a refactoring that is still experimental
};

RefactoringResult extractObjectFromArguments(const Workspace &workspace,
                                             const ExtractObjectFromArgumentsRequest &request);

// The steps of Extract Object from Arguments, exposed so the tests' deliberately naive implementation can skip the
// checks.
class ExtractObjectPlanner {
  public:
    ExtractObjectPlanner(const Workspace &workspace, ExtractObjectFromArgumentsRequest request);

    std::optional<RefusalReason> parseAndCollect();
    std::optional<RefusalReason> findFunctionAndParameters();
    // Records the first precondition that the function, a parameter or a call breaks.
    void checkPreconditions();
    [[nodiscard]] const std::optional<RefusalReason> &firstBrokenPrecondition() const { return brokenPrecondition_; }
    std::optional<RefusalReason> writeEdits();
    std::optional<RefusalReason> verify();

    [[nodiscard]] const EditPlan &plan() const { return plan_; }
    [[nodiscard]] const TranslationUnitList &units() const { return loaded_.units; }
    [[nodiscard]] std::vector<const clang::NamedDecl *> changedDeclarations() const {
        return {declarations_.begin(), declarations_.end()};
    }

  private:
    void breakPrecondition(const char *code, std::string message, const clang::ASTContext *context = nullptr,
                           clang::SourceLocation location = {}, std::string suggestion = {});
    [[nodiscard]] std::optional<FileRange> rangeAt(const clang::ASTContext &context,
                                                   clang::SourceLocation location) const;
    std::optional<RefusalReason> writeTypeDeclaration();
    // As a member's initializer, a default argument is part of the new type, which must be the same type wherever it
    // is declared, while a default argument may differ between translation units.
    std::optional<RefusalReason> checkSameDefaultInEveryUnit(const clang::ParmVarDecl *parameter) const;
    std::optional<RefusalReason> rewriteDeclaration(const clang::FunctionDecl *declaration);
    std::optional<RefusalReason> rewriteBody(const clang::FunctionDecl *definition);
    std::optional<RefusalReason> rewriteCall(const Reference &reference);

    struct InsertedText {
        std::string file;
        unsigned replacementOffset = 0;
        unsigned replacementLength = 0;
        unsigned positionInNewText = 0;
    };
    [[nodiscard]] unsigned afterOffsetOf(const InsertedText &inserted) const;

    const Workspace &workspace_;
    ExtractObjectFromArgumentsRequest request_;
    LoadedWorkspace loaded_;
    const clang::FunctionDecl *function_ = nullptr;
    unsigned firstGrouped_ = 0;
    unsigned groupedCount_ = 0;
    bool everyGroupedHasDefault_ = false;
    std::vector<const clang::FunctionDecl *> declarations_;
    std::vector<Reference> references_;
    std::optional<RefusalReason> brokenPrecondition_;
    EditPlan plan_;
    // Where the new type's name, its members' names, the new parameters' names and the uses of the new parameter
    // in the body are in the inserted text.
    std::optional<InsertedText> typeName_;
    std::vector<InsertedText> memberNames_;
    std::vector<InsertedText> parameterNames_;
    std::optional<InsertedText> definitionParameterName_;
    struct MemberName {
        InsertedText text;
        unsigned memberIndex = 0;
    };
    // Uses of the new parameter in the body (`line` in `line.price`), and member names in them and in designators.
    std::vector<InsertedText> parameterUses_;
    std::vector<MemberName> memberUses_;
    std::vector<InsertedText> typeUses_;
};

} // namespace riktig
