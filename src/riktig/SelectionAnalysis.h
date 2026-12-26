#pragma once

#include "Bindings.h"
#include "ConstantEvaluation.h"
#include "Protocol.h"
#include "Results.h"
#include "Workspace.h"

#include "clang/AST/Expr.h"
#include "clang/AST/Stmt.h"

#include <optional>
#include <set>
#include <string>
#include <vector>

namespace riktig {

// Constructing an object runs code that can keep its address: a constructor that is not trivial, a default member
// initializer, or a function whose result initializes it.
bool constructionCanKeepItsAddress(const clang::Expr *initializer);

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

    // Whether the selection is the end of the enclosing function's body and holds a `return` of that function, so that
    // the call ends the function too.
    [[nodiscard]] bool returnsFromTheEnclosingFunction() const { return !returns_.empty(); }
    // The copy constructor that the result uses for a returned or thrown variable, where the selection used the move
    // constructor and both do the same.
    [[nodiscard]] std::optional<DeclIdentity> copyInsteadOfMove(const BindingKey &key,
                                                                const DeclIdentity &identity) const;
    // An implicit move constructor names its class, at the class's own name, only where something uses it.
    [[nodiscard]] bool isInMoveConstructorNoLongerUsed(const EditMap &edits, const BindingKey &keyAfter) const;
    // Whether the call is written `return f(...);`: always, but for constructors and destructors, which can't.
    [[nodiscard]] bool callIsReturned() const;
    // Checks the return type and the paths of the new callable, as parsed from the result.
    // After the change: whether each parameter has the type of its variable.
    [[nodiscard]] std::optional<std::string> problemWithParameterTypes(const clang::FunctionDecl *newCallable) const;
    std::optional<RefusalReason> verifyReturns(const clang::FunctionDecl *newCallable) const;

    // Checks that a compiler still sees that the enclosing function can't run off its end, when the selection ends it
    // without a `return`, as by a `throw`.
    std::optional<RefusalReason> verifyEndOfTheEnclosingFunction(clang::ASTContext &contextAfter,
                                                                 const clang::CallExpr *call) const;

    // Whether the selection could be part of a constant evaluation, if the function around it can be.
    [[nodiscard]] ConstantEvaluation constantEvaluationOfTheSelection(Surroundings surroundings) const;
    // The local constant whose initializer the selection is or is part of.
    [[nodiscard]] const clang::VarDecl *constantInitializedByTheSelection() const;

    const Workspace &workspace_;
    std::string requestedFile_; // relative to the workspace root, or absolute
    Position from_;
    Position to_; // exclusive
    std::string callable_;
    ParsedWorkspace parsed_;
    TranslationUnitList translationUnits_;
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
    const clang::FunctionDecl *enclosingFunction_ = nullptr; // for a lambda, its call operator
    std::vector<const clang::ReturnStmt *> returns_;
    clang::QualType returnedType_; // set when there are returns
    std::string returnedTypeAsWritten_;
    bool needsThis_ = false;
    std::set<FileOffset> copiedInsteadOfMoved_; // names of returned or thrown variables
    std::set<DeclIdentity> classesCopiedInsteadOfMoved_;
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
    void findReturns();
    void checkReturns();
    void checkReturnType();
    void checkOperandThatIsMovedFrom(const clang::Expr *operand, clang::QualType result);
    void checkThrownVariables();
    void checkReturnedVariables();
    void checkBracedConstants(const clang::ReturnStmt *statement);
    void checkCopyElision();
    void checkDestructorsThatThrowAfterTheResult();
    void checkStorageReadByOuterDestructors();
    bool addressCanBeKept(const clang::VarDecl *variable);
    std::optional<std::string> typeForParameter(const clang::VarDecl *variable, bool byReference);
};

} // namespace riktig
