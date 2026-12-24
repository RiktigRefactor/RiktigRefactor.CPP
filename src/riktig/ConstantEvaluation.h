#pragma once

#include "Bindings.h"
#include "Workspace.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/Stmt.h"

#include "llvm/ADT/ArrayRef.h"

#include <optional>
#include <string>
#include <vector>

namespace riktig {

enum class ConstantEvaluation {
    // Every evaluation of the code reaches something that no constant evaluation can do.
    Impossible,
    // The code may be part of a constant evaluation, but a compiler may say that a function with it as its body
    // never is, and reject the function or make the lambda not constexpr.
    PossibleButCompilersMayDisagree,
    Possible,
};

// What a call of a new function in place of the code may do to the function around it.
enum class Surroundings {
    // A compiler may reject a constexpr function in which a call of one that is not constexpr takes the place of
    // code that the compiler has not seen to be never a constant.
    ConstexprFunction,
    Lambda,
};

// Whether code that runs in the given order can be part of a constant evaluation.
ConstantEvaluation constantEvaluationOf(const clang::ASTContext &context, llvm::ArrayRef<const clang::Stmt *> code,
                                        Surroundings surroundings);

// Whether clang shows that the function's body is never a constant because it uses a variable that no constant
// evaluation can use, and not because of something that compilers evaluate as an extension.
bool alwaysUsesAMutableGlobalVariable(const Workspace &workspace, const clang::FunctionDecl *function);

// A variable of the workspace whose initialization was constant before and is dynamic after.
std::optional<std::string> variableThatLostItsConstantInitialization(const std::vector<TranslationUnitBindings> &before,
                                                                     const std::vector<TranslationUnitBindings> &after);

} // namespace riktig
