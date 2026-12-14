#pragma once

#include "FunctionRefactoring.h"
#include "Protocol.h"
#include "Results.h"
#include "Workspace.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/ASTTypeTraits.h"
#include "clang/AST/Expr.h"
#include "clang/AST/Stmt.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

// Small helpers shared by the refactorings that edit text inside one function body.
namespace riktig {

// Re-parses the workspace with the edits and refuses when it no longer compiles.
std::optional<RefusalReason> verifyCompiles(const Workspace &workspace, const EditMap &edits,
                                            const std::string &refactoringName);

// The unit compiles the file. A refactoring analyzes the file in the first unit that covers it, and
// sameInEveryTranslationUnit makes sure the others agree.
bool unitCovers(const TranslationUnitBindings &unit, const std::string &file);

// Refuses when a translation unit compiles the file, or a file the result edits, as C: the tool refactors C++, and C
// differs, such as in the lifetime of a compound literal and the type of an operation on a bit-field. Also refuses when
// a translation unit reads one of those files by another name, through a symbolic link, a hard link, or another case
// of the name: the tool tells files apart by name.
RefactoringResult checkedAgainstEveryTranslationUnit(const Workspace &workspace, const std::string &file,
                                                     RefactoringResult result);

// For a refactoring that analyzes the code at the request in one translation unit: a header that several translation
// units compile can mean something else in each, such as another overload, macro, constant or type. When several
// compile the file, the refactoring runs again in a workspace of each of them alone, and is refused unless each run
// makes the same edits. Also refuses what checkedAgainstEveryTranslationUnit does.
RefactoringResult sameInEveryTranslationUnit(const Workspace &workspace, const std::string &file,
                                             const std::function<RefactoringResult(const Workspace &)> &refactor);

// The whitespace at the start of the line holding `offset`, or nothing when other text comes before `offset` on it.
std::optional<std::string> indentationIfFirstOnLine(const std::string &text, unsigned offset);
// One level of indentation, in the style of `indentation`.
std::string indentationUnit(const std::string &indentation);
// True when only whitespace follows `offset` on its line.
bool restOfLineIsBlank(const std::string &text, unsigned offset);
unsigned startOfLine(const std::string &text, unsigned offset);
unsigned endOfLine(const std::string &text, unsigned offset);

bool containsComment(const std::string &text);
bool mentionsIdentifier(const std::string &text, const std::string &name);

// The expression without implicit conversions, parentheses and temporaries around it.
const clang::Expr *withoutImplicit(const clang::Expr *expression);

// A floating-point multiplication, or an expression that gives one's value as its own: under what clang looks through
// when it ignores parentheses (`__extension__`, `_Generic`, `__builtin_choose_expr`), casts, signs, `__real__`, a
// braced initializer of one value, the right operand of a comma and the branches of a conditional expression.
bool isFloatingPointMultiplication(const clang::Expr *expression);

// The expression is an operand of an addition or subtraction, or gives its value to one through the expressions that
// isFloatingPointMultiplication looks through. A compiler that contracts floating-point arithmetic may fuse a
// multiplication there with the addition into one multiply-add, rounded once; a call or a variable between them keeps
// them apart, rounded twice.
bool isOperandOfAddition(clang::ASTContext &context, const clang::Expr *expression);

// A floating-point operation whose options let the compiler change its value by what is around it in other
// statements: fuse it with them into one operation, rounded once (`-ffp-contract=fast`), or reassociate it, use
// reciprocals, or assume no NaN, infinity or signed zero (`-ffast-math` and its parts, or their `#pragma`s). The
// result can then differ when the operation is in another function than what is around it.
bool isFloatingPointOperationRewrittenAcrossStatements(const clang::ASTContext &context, const clang::Stmt *statement);

// The expression is in the condition of a conditional expression that gives a floating-point multiplication to an
// addition or subtraction. Clang emits only the chosen branch when it can work out the condition, and then may fuse the
// multiplication with the addition; a call or a variable in the condition, or a value written out there, changes that.
bool isInConditionThatDecidesAFusion(clang::ASTContext &context, const clang::Expr *expression);

// The assignment or prefix increment or decrement, whose result refers to the variable it writes, gives that result
// only to be read or discarded, so that nothing binds a reference to it or takes its address.
bool isWriteWhoseResultIsOnlyReadOrDiscarded(clang::ASTContext &context, const clang::Expr *write);

// `__builtin_constant_p` and the object-size builtins answer what the compiler can prove about their argument where
// they are evaluated: the answer differs for a call, a variable, or the expression written out.
bool asksWhatTheCompilerKnowsAboutItsArgument(const clang::CallExpr *call);

// The expression is in an argument of a builtin that asksWhatTheCompilerKnowsAboutItsArgument.
bool isInArgumentOfBuiltinThatAsksWhatTheCompilerKnows(clang::ASTContext &context, const clang::Expr *expression);

// The variable whose initializer holds the expression, with only expressions between them.
const clang::VarDecl *variableInitializedBy(clang::ASTContext &context, const clang::Expr *expression);

// A variable of const-qualified type whose initializer the compiler can evaluate: clang uses its value as a constant
// even where the language does not make it one, as an extension, such as a `const double` in an array bound, which
// then declares no variable-length array, or in `__builtin_constant_p`.
bool isFoldedByTheCompiler(clang::ASTContext &context, const clang::VarDecl *variable);

// The expression is, or is an operand of, a value that list-initialization converts by a conversion it allows only
// because the value is a constant that the target type can represent.
bool isNarrowedByListInitialization(clang::ASTContext &context, const clang::Expr *expression);

// True when the stmt or declaration is inside a function template, a member of a class template, or a generic lambda.
bool isInTemplate(clang::ASTContext &context, const clang::DynTypedNode &node);

// The nearest enclosing function declaration.
const clang::FunctionDecl *enclosingFunctionOf(clang::ASTContext &context, const clang::DynTypedNode &node);

struct Refusal {
    const char *code;
    std::string message;
};

// The statement that holds an expression, and what that statement evaluates before the expression.
struct Placement {
    const clang::Stmt *containing = nullptr;
    std::vector<const clang::Expr *> evaluatedBefore;
    std::optional<Refusal> refusal;
};

// Climbs from the expression to the statement that holds it, collecting what that statement evaluates before the
// expression and refusing where the expression may run zero or several times.
Placement placementOf(clang::ASTContext &context, const clang::Expr *selected);

// Why `name` cannot be declared as a local of `function`: spelled in it, a macro, or declared in a scope that sees it.
std::optional<std::string> whyNameIsTaken(clang::ASTContext &context, const TranslationUnitBindings &unit,
                                          const clang::FunctionDecl *function, const std::string &fileText,
                                          const std::string &name);

// How the expression is used where it stood: by value, so that a variable or constant of the same type means the
// same. False where a reference binds to it, a template deduces from it, or the use is not one this understands.
bool contextTreatsValueByValue(clang::ASTContext &context, const clang::Expr *selected,
                               const clang::FunctionDecl *function, bool allowCaseLabel);

// The macros reachable from the identifiers in `text` expand to use __LINE__ or __COUNTER__, which differ per copy.
bool textUsesLineOrCounterMacros(clang::Preprocessor &preprocessor, const std::string &text);

} // namespace riktig
