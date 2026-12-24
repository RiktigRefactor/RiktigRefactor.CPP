#pragma once

#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/Expr.h"
#include "clang/AST/Stmt.h"

#include <vector>

namespace riktig {

// The `return` statements that end the function the statement is in, not those of a lambda or a local class in it.
std::vector<const clang::ReturnStmt *> returnsOfTheEnclosingFunction(const clang::Stmt *statement);

// Whether control can run off the end of the statements, as far as the compiler can tell. A `switch` over every
// enumerator without a `default` can, since the enumeration may hold another value.
bool canRunOffTheEnd(clang::ASTContext &context, const clang::FunctionDecl *function,
                     const std::vector<const clang::Stmt *> &statements);

} // namespace riktig
