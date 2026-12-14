#pragma once

#include "Bindings.h"
#include "Protocol.h"
#include "Results.h"
#include "Workspace.h"

#include "clang/AST/Expr.h"
#include "clang/AST/Stmt.h"

#include <optional>
#include <string>
#include <vector>

namespace riktig {

struct ExtractedParameter {
    const clang::VarDecl *variable = nullptr;
    bool byReference = true;
    std::string declaration;     // such as `int &count`
    unsigned nameOffsetInHeader; // where the parameter's name is in the inserted header
};

// What Extract Non-capturing Lambda / IIFE and Extract Method share: finding the selected expression or statements,
// the preconditions for running them inside a new callable, and the variables that become its parameters.
class SelectionAnalysis {
  public:
    // `callable` names what the selection moves into, for refusal messages: "lambda" or "function".
    SelectionAnalysis(const Workspace &workspace, std::string file, Position from, Position to, std::string callable);

    std::optional<RefusalReason> parseAndCollect();
    // Finds the selected expression or statements, and records every precondition the selection breaks.
    std::optional<RefusalReason> analyzeSelection();
    [[nodiscard]] const std::optional<RefusalReason> &firstBrokenPrecondition() const { return brokenPrecondition_; }

    // Implementation details shared with the analysis.
    void breakPrecondition(const char *code, std::string message, clang::SourceLocation location = {},
                           std::string suggestion = {});
    [[nodiscard]] bool isInSelection(clang::SourceLocation location) const;
    [[nodiscard]] const std::string &callable() const { return callable_; }

  protected:
    // How to declare `name` with the type, written so that it means the same anywhere in the translation unit.
    std::optional<std::string> declarationOfType(clang::QualType type, llvm::StringRef name);
    // The type of `sizeof` or of a pointer subtraction, which the compiler names `__size_t` or `__ptrdiff_t`: no
    // program can spell those names, and the type they stand for depends on the target.
    static bool mentionsTypeNamedByTheCompiler(clang::QualType type);

    const Workspace &workspace_;
    std::string requestedFile_; // relative to the workspace root, or absolute
    Position from_;
    Position to_; // exclusive
    std::string callable_;
    ParsedWorkspace parsed_;
    std::vector<TranslationUnitBindings> translationUnits_;
    TranslationUnitBindings *unit_ = nullptr;
    clang::ASTContext *context_ = nullptr;
    std::string file_;
    std::string text_;
    unsigned start_ = 0;
    unsigned end_ = 0;
    const clang::Expr *expression_ = nullptr;
    const clang::CompoundStmt *block_ = nullptr;
    std::vector<const clang::Stmt *> statements_;
    bool selectionEndsBlock_ = false;
    const clang::Stmt *enclosingBody_ = nullptr;
    // The function, or the lambda's call operator, whose body holds the selection.
    const clang::FunctionDecl *enclosingFunction_ = nullptr;
    bool needsThis_ = false;
    std::vector<const clang::VarDecl *> passedVariables_;
    std::vector<ExtractedParameter> parameters_;
    std::optional<RefusalReason> brokenPrecondition_;

  private:
    std::optional<RefusalReason> findSelection();
    void checkContext();
    void analyzeVariables();
    void checkStatementSelection();
    void checkExpressionSelection();
    void checkUnwindingInFunctionThatDoesNotThrow();
    void checkPreprocessor();
    // A header that several translation units compile can mean other types in each.
    void checkEveryTranslationUnitAgrees();
    std::optional<std::string> typeForParameter(const clang::VarDecl *variable, bool byReference);
};

} // namespace riktig
