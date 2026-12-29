# Hazards

How Extract Method, and [Change Comment and Remove Comment](#change-comment-and-remove-comment), answer every entry of the [hazard catalogue](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md).
The others have no answers here yet.

- **Cannot arise**, **Refused**, **Preserved** and **Limitation** are the kinds of answer the catalogue defines.
- Test cases are directories under `tests/cases/extract-method`, unless a section says otherwise.
- `MethodPlanner` is in `src/riktig/ExtractMethod.cpp`, and `SelectionAnalysis`, which Extract Non-capturing Lambda / IIFE shares, in `src/riktig/SelectionAnalysis.cpp`.

## What the answers rely on

1. Every translation unit in `compile_commands.json` compiles, and clang binds its code as the compiler that builds it does.
1. Everything that is compiled with the code is in `compile_commands.json`, in the configuration it describes.
1. The program has no undefined behavior and no data races on the state the selection touches.

The [checks after the change](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/correctness-and-refusal-principles.md#verification-after-transformation) are a backstop for the answers, not a replacement.

## [H-1](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-1-capture-hiding-and-overloads): Capture, hiding and overloads

**Refused** by `MethodPlanner::checkName`: the new name may not be written as a token in any workspace file that a translation unit of the edited files reads.
A `static` function's name may not have been seen anywhere in its translation unit, library headers included, so no call in a template can find it by argument-dependent lookup; a member's name may not be a member of a base class, or mean anything in the scopes around the class, and no macro expanded in the workspace may make it, by pasting tokens or in a definition outside the workspace.
So the new function hides nothing, overloads nothing, and no existing name can come to mean it.
A selection that uses a block-scope declaration of a function or variable, such as `int pick(double);` in the enclosing function, which hides the other declarations of the name there, is **Refused**.
`MethodPlanner::verify` re-binds every name in the workspace, and checks that the new call is the only name that binds to the new function.
The parameters have the names of the variables they replace; a selected statement that declares one of those names would redeclare a parameter, and is **Refused**.
Cases: `name/collides-with-local`, `name/collides-with-member`, `name/collides-with-inherited-member`, `name/collides-with-global`, `name/collides-with-overload`, `name/used-in-nested-type`, `name/used-by-derived-class-in-another-file`, `name/declared-in-included-header`, `name/declared-in-library-base-class`, `name/made-by-token-pasting`, `selection/declaration-redeclares-a-parameter`, `refuse/block-scope-function-declaration`.

## [H-2](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-2-choices-made-without-a-name): Choices made without a name

**Preserved**, and **Refused** where it can't be: each parameter has the type of its variable, and the call has the type and value category of the selection, which `verify` checks, so overload resolution and conversions around and inside the selection choose as before.
A member function keeps the `const` and `volatile` of the enclosing one, so `this` has the same type.
`SelectionAnalysis` refuses an expression whose meaning depends on how it is used: a null pointer constant, a function name, a string literal that initializes an array, a variable that `return` moves from, a volatile object, a bit-field, an element of a vector type, which no reference can bind to.
Cases: `refuse/vector-element`, `expression/lvalue-assigned`, `expression/class-prvalue`, `member/const-member-keeps-overload`, `selection/null-pointer-constant`, `selection/moved-from-by-return`, `selection/volatile-object`.

## [H-3](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-3-relationships-that-no-reference-names): Relationships that no reference names

**Refused**: the new function is a `static` function with a name new to its translation unit, or a private member whose name no base class has and no file that sees the class writes, so it overrides nothing and no derived class overrides or hides it.
`verify` checks that it is not virtual and overrides nothing.
Cases: `name/collides-with-inherited-member`, `name/declared-in-library-base-class`, `name/used-by-derived-class-in-another-file`.

## [H-4](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-4-names-the-language-or-runtime-looks-up-by-convention): Names the language or runtime looks up by convention

**Refused** by `checkName`: names the language or its library looks up, such as `main`, `begin`, `end`, `swap`, `get` and the coroutine and structured-binding names, names that common libraries call through a befriended class, such as `serialize`, `save` and `load`, and keywords.
Cases: `name/has-a-role-by-convention`, `name/serialization-hook`, `name/keyword`.

## [H-5](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-5-binding-at-run-time): Binding at run time

**Cannot arise** for the new function: C++ finds no function by name at run time, except through the dynamic linker, which does not see a function with internal linkage, and sees a new member only under its new name.
**Preserved** inside the selection: a virtual call dispatches on the same object.

## [H-6](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-6-names-in-strings): Names in strings

**Cannot arise** for a `static` function, which nothing finds by a string at run time.
**Limitation**: a string that is the mangled name of a new member function, which the program gives to a function such as `dlsym`, would find it.
A name that a macro could turn into a string is **Refused**: the new name may not be a macro argument or be in a directive.
Cases: `name/is-a-macro`.

## [H-7](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-7-order-and-count): Order and count

**Preserved**: the selection runs once, where it was.
The arguments are names of variables, so evaluating them does nothing; a by-value parameter copies a scalar that the selection only reads and nothing aliases.
A selection that returns ends the function, and so does the call that replaces it, because every path through the selection returns, throws or never ends, and nothing follows the call.
**Refused** by `SelectionAnalysis::checkReturns`: a selection that returns and is not the end of the function's body, or that can run off its end in a function that returns a value.
**Refused** by `SelectionAnalysis::verifyEndOfTheEnclosingFunction`: a selection without `return` that a function which returns a value ends in, as with `throw`, since a compiler would see the function run off its end after the call.
Cases: `expression/evaluation-order`, `statements/loop-with-break`, `selection/return-in-statements`, `tail-return/guard-and-last-return`, `tail-return/paths-that-throw-or-never-end`, `tail-return/void-function-runs-off-the-end`, `tail-return/constructor-and-its-members`, `tail-return/last-in-a-nested-block`, `tail-return/main-runs-off-its-end`, `tail-return/switch-over-every-enumerator`, `tail-return/condition-is-a-local-constant`, `selection/throw-ends-a-function-that-returns-a-value`, `selection/last-branch-throws-in-a-lambda-that-returns-a-value`, `statements/throw-before-a-return`.

## [H-8](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-8-arguments-that-are-not-always-evaluated): Arguments that are not always evaluated

**Cannot arise**: the arguments are variables, which have no effects to skip or add.
A selection in an unevaluated operand is **Refused**.
Cases: `selection/unevaluated-operand`.

## [H-9](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-9-constants): Constants

**Preserved**: the new function is `constexpr` or `consteval` when the enclosing function or lambda is, so the call is a constant wherever the selection was, also when only some paths through the selection can be.
`MethodPlanner::decideConstexpr` leaves the keyword out only when `constantEvaluationOf` shows that every path through the selection reaches something no constant evaluation can do, so the enclosing function was a constant only on paths that do not reach the selection.
**Refused**: a selection that must be a constant expression (a `case` label, an array bound), the initializer of a constant when the new function is not `constexpr`, a constant that the selection names without needing its definition, and `__builtin_constant_p` and the object-size builtins, which answer whether the compiler knows a local constant where they are called.
So is a selection in the argument of one of these, about which the compiler knows less as a call; a constant that braces narrow, or an operand of one, when the new function is not `constexpr`; and the initializer of a variable of const type whose value clang can work out, which it uses as a constant even where the language does not make it one, such as a `const double` in an array bound or a const pointer in `__builtin_constant_p`.
A selection that could be a constant is also **Refused** when a compiler might reject the new function as `constexpr`, because all paths use what is evaluated only as an extension, or reach a call of a function that is not `constexpr` under a condition the compiler knows.
`verify` checks that no variable of the workspace lost its constant initialization.
**Limitation**: the call uses up one more level of the compiler's limit on nested `constexpr` calls, so a recursion that is just within the limit can exceed it; `verify` sees that only for Clang's limit and for the variables of the workspace.
A variable declared before the selection that is used in what the compiler evaluates (an array bound, a template argument, the initializer of a selected constant, a constant that braces narrow) is **Refused**, since the parameter that takes its place is not a constant.
A constant in a returned braced list, which could be narrowed only as a constant, is **Refused**.
The compiler rejects whatever else stops being a constant.
Cases: `constant-evaluation/*`, `tail-return/constant-in-returned-braces`, `tail-return/constexpr-function-with-a-call-that-is-not`, `context/constexpr-used-in-constant-initializer`, `context/consteval-function`, `lambda/uses-lambda-parameters`, `lambda/calls-function-that-is-not-constexpr`, `refuse/initializer-of-constant`, `selection/case-label`, `selection/constant-needs-no-definition`, `selection/builtin-constant-p-of-a-local-constant`, `selection/argument-of-object-size`, `selection/constant-narrowed-by-list-initialization`, `selection/operand-of-a-constant-narrowed-by-list-initialization`, `selection/local-constant-in-a-narrowed-sum`, `refuse/initializer-of-a-const-double`, `refuse/initializer-of-a-const-pointer`.

## [H-10](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-10-arithmetic-context): Arithmetic context

**Preserved**: parameter and return types are the types of the variables and of the selection, so nothing is converted, and `verify` compares the types.
A selection that returns converts its operands to the enclosing function's return type, which the new function has too; a deduced type that depends on the target is **Refused**.
A `#pragma` or `_Pragma` operator that could set the floating-point mode or the packing differently for the new function is **Refused**, and so is a floating-point multiplication that an addition or subtraction around it could fuse with into one multiply-add, also through what clang looks through when it ignores parentheses (`__extension__`, `_Generic`, `__builtin_choose_expr`), casts, signs, `__real__`, a braced initializer of one value such as `double{...}`, the right operand of a comma and the branches of a conditional expression.
So is a selection in the condition of a conditional expression that gives such a multiplication, since clang emits only the chosen branch, and so can fuse it, when it works out the condition, which it does not for a call.
Floating-point arithmetic whose options let the compiler fuse or rearrange it with arithmetic in other statements is **Refused** too: `-ffp-contract=fast`, `-ffast-math` and its parts, such as `-fassociative-math` and `-ffinite-math-only`, or their `#pragma`s.
**Limitation**: an operation on constants that the compiler works out while compiling, such as `1.0 / 3.0`, runs when the program runs once part of it is the new call.
It then rounds in the rounding mode set at run time, such as by `fesetround`, and raises floating-point exception flags; a program may rely on either only under `#pragma STDC FENV_ACCESS ON`, where the compiler does not work such operations out early.
**Limitation**: a compiler that contracts or widens floating-point arithmetic within one expression in other ways may do so differently across the call; the standard allows either result.
Cases: `tail-return/converted-to-the-return-type`, `tail-return/deduced-type-depends-on-the-target`, `expression/arithmetic`, `refuse/pragma-before-function`, `refuse/pragma-before-selection`, `selection/multiplication-contracted-with-addition`, `selection/multiplication-contracted-through-a-cast`, `selection/cast-of-multiplication-contracted-with-addition`, `selection/multiplication-contracted-through-a-comma`, `selection/multiplication-contracted-through-a-conditional`, `selection/multiplication-contracted-through-extension`, `selection/multiplication-contracted-through-a-generic-selection`, `selection/multiplication-contracted-through-a-functional-cast`, `selection/condition-of-a-contracted-conditional`, `refuse/multiplication-contracted-across-statements`, `refuse/pragma-operator-before-selection`, `refuse/pragma-operator-in-macro-before-selection`, `refuse/microsoft-pragma-in-macro-before-selection`.

## [H-11](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-11-copies-of-values): Copies of values

**Preserved**: only scalars that the selection only reads, that have a value from their declaration, and that nothing aliases, also through the result of an assignment or increment, which refers to the variable, are copied; every other variable is passed by reference, and a variable that the result refers to always is.
So a variable that may have no value yet is not read by the call.
A class prvalue is returned without a copy.
**Refused**: `throw x;` and, in a selection that returns, `return x;` of a variable passed by reference, which the enclosing function moved from or built in place, unless it is a trivially copyable aggregate, whose copy is the same as a move, and nothing could have kept its address; a class returned before C++17, which `-fno-elide-constructors` moves; and a returned local whose moves could be observed, when an earlier `return` can keep the compiler from building it in place.
Cases: `tail-return/returned-outer-variable-is-moved`, `tail-return/returns-an-outer-aggregate`, `tail-return/returns-an-outer-aggregate-that-refers-to-itself`, `tail-return/returns-an-outer-aggregate-that-can-only-be-moved`, `tail-return/throws-an-outer-aggregate`, `tail-return/thrown-outer-variable-is-moved`, `selection/thrown-outer-variable-is-moved`, `selection/thrown-outer-variable-in-an-expression-is-moved`, `tail-return/returned-scalar-chooses-a-move-constructor`, `tail-return/earlier-return-keeps-a-move`, `expression/class-prvalue`, `expression/aliased-variable-passed-by-reference`, `expression/whole-selection-is-a-variable`, `expression/writes-variable`, `expression/variable-that-may-have-no-value`, `statements/several-writes`, `statements/variable-aliased-by-the-result-of-an-increment`, `refuse/class-result-before-cxx17`.

## [H-12](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-12-identity-of-objects-and-functions): Identity of objects and functions

**Preserved**: references and `this` keep the identity of objects.
The address of the new function is never taken.
A selection that observes its function is **Refused** (see H-20).
Cases: `expression/lvalue-assigned`, `member/uses-this`.

## [H-13](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-13-lifetime): Lifetime

**Refused** by `SelectionAnalysis`: a temporary that would be destroyed when the function returns while the rest of its full-expression could still refer to it, a variable declared in the selection that needs destruction or has a cleanup attribute, a declaration used after the selection, and `alloca`.
In a selection that ends its block, also a variable whose address could be kept and read by the destructor of an object declared before the selection.
In a selection that returns, also a returned object whose address could be, and an object whose destructor can throw after a class result is built.
The other variables of the selection are destroyed before those of the enclosing function, as they were.
Cases: `tail-return/selected-local-returned-in-place`, `tail-return/outer-destructor-reads-selected-local`, `tail-return/outer-destructor-reads-returned-object`, `tail-return/destructor-throws-after-the-result`, `tail-return/address-kept-beside-a-string`, `tail-return/deleter-reads-a-selected-local`, `tail-return/allocator-reads-a-selected-local`, `tail-return/constructor-initializer-keeps-an-address`, `selection/outer-destructor-reads-selected-local`, `selection/outer-destructor-in-a-switch-reads-selected-local`, `selection/temporary-destroyed-early`, `selection/temporary-address-kept-by-a-call`, `selection/destructor-runs-early`, `selection/cleanup-attribute`, `selection/declaration-used-after`, `selection/alloca`, `statements/local-declarations-stay-inside`.

## [H-14](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-14-initialization-of-the-types-or-modules-involved): Initialization of the types or modules involved

**Cannot arise**: a function adds no initialization, and a new member function does not change the layout of its class.
A selection that uses a static local, or initializes one, is **Refused**.
Cases: `refuse/uses-static-local`.

## [H-15](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-15-failure): Failure

**Preserved**: the new function is never `noexcept`, which `verify` checks, so an exception leaves it as it left the selection and reaches the same handlers, and a `noexcept` enclosing function still terminates.
**Refused**: an object with a destructor in a selection whose enclosing function does not throw: whether the stack is unwound before `std::terminate` is implementation-defined, and clang destroys the objects of the new function, but not those of the function that does not throw.
**Limitation**: the call uses one more stack frame, so a program at the edge of its stack can overflow.
Cases: `context/noexcept-function-with-handler`, `selection/local-destroyed-while-leaving-noexcept-function`.

## [H-16](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-16-suspension-and-concurrency): Suspension and concurrency

**Refused**: a selection with `co_await`, `co_yield` or `co_return`, or in a coroutine.
Otherwise **Cannot arise**: the same code runs on the same thread, on the same objects.

## [H-17](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-17-access-linkage-and-scope-of-the-new-place): Access, linkage and scope of the new place

**Preserved**: a selection that uses `this` or a non-public member becomes a private member of the same class, which has the same access.
**Refused** by `MethodPlanner::findNewHome`: access that the enclosing function has only as a friend, anything declared in the enclosing function that is not passed (a static local, a local type, enumerator or `using`), a function declared after the new function's place, and a `static` function in a header.
A type that a declaration around the new function hides where the selection names it from the global namespace, such as `::T` in a namespace or class that declares another `T`, is written from the global namespace, also in a definition outside the class.
`verify` checks the linkage and access of the new function, and the compiler the rest.
Cases: `name/parameter-type-hidden-in-the-namespace`, `name/enumeration-hidden-in-the-namespace`, `member/return-type-hidden-in-the-class`, `member/uses-private-static-member`, `member/private-alias-in-a-parameter-type`, `member/no-members-used-becomes-free-function`, `refuse/friend-uses-private-member`, `refuse/friend-defined-in-class`, `refuse/uses-static-local`, `refuse/uses-local-enumerator`, `refuse/local-type`, `refuse/using-directive-in-function`, `refuse/calls-enclosing-function-declared-later`, `refuse/free-function-in-header`, `refuse/member-of-local-class`.

## [H-18](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-18-attributes-and-markers-tied-to-a-declaration): Attributes and markers tied to a declaration

**Refused**: an enclosing function with an attribute outside the list known to leave the body alone, a `#pragma` directly before the function, and a linkage specification the new function would end up in.
Cases: `refuse/attribute-the-tool-does-not-know`, `refuse/pragma-before-function`, `refuse/linkage-specification-before-function`.

## [H-19](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-19-code-the-tool-does-not-see-in-this-configuration): Code the tool does not see in this configuration

**Refused**: a new name that is written in code that conditional compilation skips, a macro in the selection, a directive or `_Pragma` operator between the start of the function and the selection, and a directive in the body of the class that gets the declaration.
The new function returns `auto` where the type of the selection is `long`, `long long` or their unsigned types with no alias, as arithmetic on `std::size_t` or `std::int64_t` can give here, and another target makes narrower or a different type.
**Refused** by `runInEveryContext`: a file that several translation units compile and in which the refactoring would write other code for one of them, and a file that a translation unit compiles as C, where a compound literal lives until the end of its block and the value of an assignment to a bit-field is still a bit-field.
**Limitation**: code that only another `compile_commands.json` compiles.
Cases: `expression/product-of-sizeof-and-size-t`, `name/in-conditionally-excluded-code`, `selection/macro-in-selection`, `refuse/pragma-before-selection`, `refuse/pragma-operator-before-selection`, `refuse/class-with-directive-in-body`, `contexts/overload-that-changes-its-argument-in-one-file`, `contexts/header-with-another-type-in-each-file`, `refuse/c-translation-unit`.

## [H-20](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-20-where-code-runs-seen-from-inside): Where code runs, seen from inside

**Refused** by `SelectionAnalysis`: `__func__`, `__PRETTY_FUNCTION__` and `std::source_location::current()`, also in a lambda or a local class in the selection, whose names include the enclosing function's, and in a default argument or a default member initializer, which give the place where they are used; calls that depend on the stack frame, such as `alloca`, `setjmp` and `__builtin_frame_address`, and inline assembly, which can read the stack pointer or the frame.
**Limitation**: stack traces, debuggers and profilers show one more function.
**Limitation**: the name that `typeid(...).name()` gives a local class or a lambda declared in the selection includes the name of the function it is declared in (see [limitations](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/limitations.md#reflection-and-dynamic-access)).
Cases: `selection/function-name`, `refuse/pretty-function-in-a-lambda`, `refuse/source-location-default-member-initializer-in-a-lambda`, `selection/alloca`, `selection/inline-assembly`.

## Change Comment and Remove Comment

[Their page](change-comment.md) has the details.
Test cases are directories under `tests/cases`.

| Hazard | Answer |
| --- | --- |
| H-1 to H-18 | **Cannot arise.** `planCommentEdit` compares the tokens and directives of the file before preprocessing, and `CommentChange::verify` those of every translation unit after it, so every name, call and expression is the one that it was. |
| H-19 Code the tool does not see in this configuration | **Preserved.** Conditional compilation does not decide what is a comment, and the tokens before preprocessing are those of every configuration: `change-comment/directives/new-line-that-looks-like-a-directive`, `old-line-that-looks-like-a-directive`, `raw-string-with-a-line-that-looks-like-a-directive`. In a directive and in the arguments of what any file defines as a macro, a space stays: `remove-comment/macros/argument-of-a-macro-of-another-configuration`. **Refused** where language versions read the comment in different ways, and where every translation unit skips the code around it: `change-comment/refused/raw-string-in-one-language-version-only`, `in-skipped-code`. **Limitation**: a macro that no file read by a translation unit defines. |
| H-20 Where code runs, seen from inside | **Preserved** for the text that a macro makes of its argument: `remove-comment/macros/argument-that-becomes-a-string`, `argument-of-assert`. **Limitation**: line numbers change, also in names made of them: `change-comment/directives/unique-names-with-line-numbers`. |
| H-21 Comments that something reads | **Refused** where a program makes code of the comment: `change-comment/refused/comment-of-glib-mkenums`, `new-comment-of-glib-mkenums`, `comment-in-a-class-of-unreal`. **Warning** for a comment that another tool reads: `change-comment/basic/old-comment-that-a-tool-reads`. A text that ends the comment early or hides code is refused: `change-comment/refused/new-text-that-ends-early`, `line-comment-before-code`, `new-text-that-ends-in-a-backslash`, `new-text-that-ends-in-a-trigraph`. Tokens stay apart: `remove-comment/spaces/between-words`, `between-operators`, `before-the-suffix-of-a-literal`. The test `every-comment` removes and replaces every comment of the test cases, and compares the output of clang's preprocessor. |

## Adversarial passes

A pass is made by a different model than the one that wrote the checks, which sees the specification, the hazard catalogue and the built tool, but not the source, the tests or this page.

| Date | Attacks | Ways found for Extract Method to change behavior |
| --- | --: | --- |
| 2026-12-14 | about 600, and 2,604 random selections | An object destroyed while an exception leaves a function that does not throw (H-15), a local constant that became a parameter (H-9), a variable with no value yet copied (H-11), a `_Pragma` operator before the selection (H-10, H-19), a multiplication fused through a comma or a conditional expression (H-10), and inline assembly (H-20). |
| 2026-12-14, second pass | the first findings again, in other forms | A variable aliased by the result of an assignment or increment (H-11), a multiplication fused through `__extension__`, `_Generic` or `double{...}` (H-10), types that differ between translation units (H-19), an argument of `__builtin_constant_p`, and the initializer of a const variable that clang folds (H-9). |
| 2026-12-14, third pass | about 590, many with several translation units, C, other language versions and optimization flags | A header analyzed only as one translation unit compiles it, and files compiled as C (H-19), the function name seen in a lambda or through a default argument (H-20), arithmetic fused or rearranged across statements, and a class moved before C++17 (H-10, H-11). |
| 2026-12-14, fourth pass | about 380, many with several translation units and spellings of an include | A file that a translation unit reads under another name (H-19). |

All but the last have a case above; the last is refused with `several-file-names`.
