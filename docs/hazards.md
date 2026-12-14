# Hazards

How Extract Method answers every entry of the [hazard catalogue](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md).
The other refactorings have no answers here yet.

- **Cannot arise**, **Refused**, **Preserved** and **Limitation** are the kinds of answer the catalogue defines.
- Test cases are directories under `tests/cases/extract-method`.
- `MethodPlanner` is in `src/riktig/ExtractMethod.cpp`, and `SelectionAnalysis`, which Extract Non-capturing Lambda / IIFE shares, in `src/riktig/SelectionAnalysis.cpp`.

## What the answers rely on

1. Every translation unit in `compile_commands.json` compiles, and clang binds its code as the compiler that builds it does.
1. Everything that is compiled with the code is in `compile_commands.json`, in the configuration it describes.
1. The program has no undefined behavior and no data races on the state the selection touches.

The [checks after the change](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/principles.md#verification-after-transformation) are a backstop for the answers, not a replacement.

## [H-1](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-1-capture-hiding-and-overloads): Capture, hiding and overloads

**Refused** by `MethodPlanner::checkName`: the new name may not be written as a token in any workspace file that a translation unit of the edited files reads.
A `static` function's name may not have been seen anywhere in its translation unit, library headers included, so no call in a template can find it by argument-dependent lookup; a member's name may not be a member of a base class, or mean anything in the scopes around the class, and no macro expanded in the workspace may make it, by pasting tokens or in a definition outside the workspace.
So the new function hides nothing, overloads nothing, and no existing name can come to mean it.
A selection that uses a block-scope declaration of a function or variable, such as `int pick(double);` in the enclosing function, which hides the other declarations of the name there, is **Refused**.
`MethodPlanner::verify` re-binds every name in the workspace, and checks that the new call is the only name that binds to the new function.
The parameters have the names of the variables they replace; a selected statement that declares one of those names would redeclare a parameter, and is **Refused**.
Cases: `name/collides-with-local`, `name/collides-with-member`, `name/collides-with-inherited-member`, `name/collides-with-global`, `name/collides-with-overload`, `name/used-in-nested-type`, `name/used-by-derived-class-in-another-file`, `name/declared-in-included-header`, `name/declared-in-library-base-class`, `name/made-by-token-pasting`, `selection/declaration-redeclares-a-parameter`, `refuse/block-scope-function-declaration`.

## [H-2](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-2-choices-made-without-a-name): Choices made without a name

**Preserved**, and **Refused** where it can't be: each parameter has the type of its variable, and the call has the type and value category of the selection, which `verify` checks, so overload resolution and conversions around and inside the selection choose as before.
A member function keeps the `const` and `volatile` of the enclosing one, so `this` has the same type.
`SelectionAnalysis` refuses an expression whose meaning depends on how it is used: a null pointer constant, a function name, a string literal that initializes an array, a variable that `return` moves from, a volatile object, a bit-field, an element of a vector type, which no reference can bind to.
Cases: `refuse/vector-element`, `expression/lvalue-assigned`, `expression/class-prvalue`, `member/const-member-keeps-overload`, `selection/null-pointer-constant`, `selection/moved-from-by-return`, `selection/volatile-object`.

## [H-3](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-3-relationships-that-no-reference-names): Relationships that no reference names

**Refused**: the new function is a `static` function with a name new to its translation unit, or a private member whose name no base class has and no file that sees the class writes, so it overrides nothing and no derived class overrides or hides it.
`verify` checks that it is not virtual and overrides nothing.
Cases: `name/collides-with-inherited-member`, `name/declared-in-library-base-class`, `name/used-by-derived-class-in-another-file`.

## [H-4](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-4-names-the-language-or-runtime-looks-up-by-convention): Names the language or runtime looks up by convention

**Refused** by `checkName`: names the language or its library looks up, such as `main`, `begin`, `end`, `swap`, `get` and the coroutine and structured-binding names, names that common libraries call through a befriended class, such as `serialize`, `save` and `load`, and keywords.
Cases: `name/has-a-role-by-convention`, `name/serialization-hook`, `name/keyword`.

## [H-5](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-5-binding-at-run-time): Binding at run time

**Cannot arise** for the new function: C++ finds no function by name at run time, except through the dynamic linker, which does not see a function with internal linkage, and sees a new member only under its new name.
**Preserved** inside the selection: a virtual call dispatches on the same object.

## [H-6](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-6-names-in-strings): Names in strings

**Cannot arise**: no string names a C++ function at run time.
A name that a macro could turn into a string is **Refused**: the new name may not be a macro argument or be in a directive.
Cases: `name/is-a-macro`.

## [H-7](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-7-order-and-count): Order and count

**Preserved**: the selection runs once, where it was.
The arguments are names of variables, so evaluating them does nothing; a by-value parameter copies a scalar that the selection only reads and nothing aliases.
Cases: `expression/evaluation-order`, `statements/loop-with-break`.

## [H-8](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-8-arguments-that-are-not-always-evaluated): Arguments that are not always evaluated

**Cannot arise**: the arguments are variables, which have no effects to skip or add.
A selection in an unevaluated operand is **Refused**.
Cases: `selection/unevaluated-operand`.

## [H-9](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-9-constants): Constants

**Preserved**: the new function is `constexpr` or `consteval` when the enclosing function or lambda is, so the call is a constant wherever the selection was; it stays `constexpr` when the selection calls a function that is not `constexpr` on only some paths.
**Refused**: a selection that must be a constant expression (a `case` label, an array bound), the initializer of a constant, or a constant that list-initialization narrows or an operand of one, when the new function is not `constexpr`, a constant that the selection names without needing its definition, any local constant that the selection uses, which as a parameter would not be one, so an initializer that was evaluated at compile time would run at run time, and a constant expression that needs it (a template argument, an argument of an immediate function, a value that braces narrow) would not compile, and `__builtin_constant_p` and the object-size builtins, which answer whether the compiler knows a local constant where they are called, and a selection in their argument, about which the compiler knows less as a call, and the initializer of a variable of const type whose value clang can work out, which it uses as a constant even where the language does not make it one, such as a `const double` in an array bound or a const pointer in `__builtin_constant_p`.
The compiler rejects whatever else stops being a constant.
Cases: `context/constexpr-used-in-constant-initializer`, `context/constexpr-calls-function-that-is-not-constexpr-on-one-path`, `context/consteval-function`, `lambda/uses-lambda-parameters`, `lambda/calls-function-that-is-not-constexpr`, `refuse/initializer-of-constant`, `selection/case-label`, `selection/constant-narrowed-by-list-initialization`, `selection/operand-of-a-constant-narrowed-by-list-initialization`, `selection/local-constant-in-a-narrowed-sum`, `selection/constant-needs-no-definition`, `selection/local-constant-as-template-argument`, `selection/local-constant-becomes-a-parameter`, `selection/builtin-constant-p-of-a-local-constant`, `selection/argument-of-object-size`, `refuse/initializer-of-a-const-double`, `refuse/initializer-of-a-const-pointer`.

## [H-10](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-10-arithmetic-context): Arithmetic context

**Preserved**: parameter and return types are the types of the variables and of the selection, so nothing is converted, and `verify` compares the types.
A `#pragma` or `_Pragma` operator that could set the floating-point mode or the packing differently for the new function is **Refused**, and so is a floating-point multiplication that an addition or subtraction around it could fuse with into one multiply-add, also through what clang looks through when it ignores parentheses (`__extension__`, `_Generic`, `__builtin_choose_expr`), casts, signs, `__real__`, a braced initializer of one value such as `double{...}`, the right operand of a comma and the branches of a conditional expression; and a selection in the condition of a conditional expression that gives such a multiplication, since clang emits only the chosen branch, and so can fuse it, when it works out the condition, which it does not for a call.
Floating-point arithmetic in the selection whose options let the compiler fuse or rearrange it with arithmetic in other statements is **Refused** too: `-ffp-contract=fast`, `-ffast-math` and its parts, such as `-fassociative-math` and `-ffinite-math-only`, or their `#pragma`s.
Before C++17, a class prvalue the new function returns may be copied or moved, as `-fno-elide-constructors` does, which is **Refused**; C++17 constructs it in place.
**Limitation**: a compiler that contracts or widens floating-point arithmetic within one expression in other ways may do so differently across the call; the standard allows either result.
**Limitation**: an operation on constants that the compiler works out while compiling, such as `1.0 / 3.0`, or the conversion of the `int` `16777217` to `float`, runs when the program runs once part of it is the new call, even at `-O0`: it then rounds in the rounding mode set at run time, such as by `fesetround`, and raises floating-point exception flags, such as `FE_INEXACT`. A program may rely on either only under `#pragma STDC FENV_ACCESS ON` (C++ [cfenv.syn], C 7.6.1), where the compiler does not work such operations out early; without it, as here, the standard leaves the result undefined. A narrower refusal, such as of an integer selection converted to a floating-point type it cannot represent exactly, would not cover the other operations.
Cases: `refuse/multiplication-contracted-across-statements`, `refuse/class-result-before-cxx17`, `expression/arithmetic`, `refuse/pragma-before-function`, `refuse/pragma-before-selection`, `refuse/pragma-operator-before-selection`, `refuse/pragma-operator-in-macro-before-selection`, `selection/multiplication-contracted-with-addition`, `selection/multiplication-contracted-through-a-cast`, `selection/cast-of-multiplication-contracted-with-addition`, `selection/multiplication-contracted-through-a-comma`, `selection/multiplication-contracted-through-a-conditional`, `selection/multiplication-contracted-through-extension`, `selection/multiplication-contracted-through-a-generic-selection`, `selection/multiplication-contracted-through-a-functional-cast`, `selection/condition-of-a-contracted-conditional`.

## [H-11](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-11-copies-of-values): Copies of values

**Preserved**: only scalars that the selection only reads, that are initialized where they are declared, and that nothing aliases, also through the result of an assignment or increment, which refers to the variable, are copied; every other variable is passed by reference, and a variable that the result refers to always is, so a variable that may have no value yet is not read by the call.
**Refused**: a `throw` that moves from a variable that would become a parameter, which, as a reference, it would copy.
A class prvalue is returned without a copy.
Cases: `expression/class-prvalue`, `expression/aliased-variable-passed-by-reference`, `expression/whole-selection-is-a-variable`, `expression/writes-variable`, `expression/uninitialized-variable-passed-by-reference`, `statements/several-writes`, `statements/variable-aliased-by-the-result-of-an-increment`, `selection/thrown-variable-moved-from`.

## [H-12](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-12-identity-of-objects-and-functions): Identity of objects and functions

**Preserved**: references and `this` keep the identity of objects.
The address of the new function is never taken.
A selection that observes its function is **Refused** (see H-20).
Cases: `expression/lvalue-assigned`, `member/uses-this`.

## [H-13](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-13-lifetime): Lifetime

**Refused** by `SelectionAnalysis`: a temporary that would be destroyed when the function returns while the rest of its full-expression could still refer to it, a variable declared in the selection that needs destruction or has a cleanup attribute, a declaration used after the selection, and `alloca`.
A translation unit compiled as C is **Refused** for every refactoring: a C compound literal lives until the end of its block, and the value of an assignment to a bit-field is still a bit-field there, among other differences.
Cases: `refuse/c-translation-unit`, `selection/temporary-destroyed-early`, `selection/temporary-address-kept-by-a-call`, `selection/destructor-runs-early`, `selection/cleanup-attribute`, `selection/declaration-used-after`, `selection/alloca`, `statements/local-declarations-stay-inside`.

## [H-14](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-14-initialization-of-the-types-or-modules-involved): Initialization of the types or modules involved

**Cannot arise**: a function adds no initialization, and a new member function does not change the layout of its class.
A selection that uses a static local, or initializes one, is **Refused**.
Cases: `refuse/uses-static-local`.

## [H-15](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-15-failure): Failure

**Preserved**: the new function is never `noexcept`, which `verify` checks, so an exception leaves it as it left the selection and reaches the same handlers, and a `noexcept` enclosing function still terminates.
**Refused**: an object with a destructor in a selection whose enclosing function does not throw: whether the stack is unwound before `std::terminate` is implementation-defined, and clang destroys the objects of the new function, but not those of the function that does not throw.
**Limitation**: the call uses one more stack frame, so a program at the edge of its stack can overflow.
Cases: `context/noexcept-function-with-handler`, `selection/local-destroyed-while-leaving-noexcept-function`.

## [H-16](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-16-suspension-and-concurrency): Suspension and concurrency

**Refused**: a selection with `co_await`, `co_yield` or `co_return`, or in a coroutine.
Otherwise **Cannot arise**: the same code runs on the same thread, on the same objects.

## [H-17](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-17-access-linkage-and-scope-of-the-new-place): Access, linkage and scope of the new place

**Preserved**: a selection that uses `this` or a non-public member becomes a private member of the same class, which has the same access.
**Refused** by `MethodPlanner::findNewHome`: access that the enclosing function has only as a friend, anything declared in the enclosing function that is not passed (a static local, a local type, enumerator or `using`), a function declared after the new function's place, and a `static` function in a header.
A type that a declaration around the new function hides where the selection names it from the global namespace, such as `::T` in a namespace or class that declares another `T`, is written from the global namespace, also in a definition outside the class.
`verify` checks the linkage and access of the new function, and the compiler the rest.
Cases: `name/parameter-type-hidden-in-the-namespace`, `name/enumeration-hidden-in-the-namespace`, `member/return-type-hidden-in-the-class`, `member/uses-private-static-member`, `member/private-alias-in-a-parameter-type`, `member/no-members-used-becomes-free-function`, `refuse/friend-uses-private-member`, `refuse/friend-defined-in-class`, `refuse/uses-static-local`, `refuse/uses-local-enumerator`, `refuse/local-type`, `refuse/using-directive-in-function`, `refuse/calls-enclosing-function-declared-later`, `refuse/free-function-in-header`, `refuse/member-of-local-class`.

## [H-18](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-18-attributes-and-markers-tied-to-a-declaration): Attributes and markers tied to a declaration

**Refused**: an enclosing function with an attribute outside the list known to leave the body alone, a `#pragma` directly before the function, and a linkage specification the new function would end up in.
Cases: `refuse/attribute-the-tool-does-not-know`, `refuse/pragma-before-function`, `refuse/linkage-specification-before-function`.

## [H-19](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-19-code-the-tool-does-not-see-in-this-configuration): Code the tool does not see in this configuration

**Refused**: a file that several translation units compile, such as a header, where the refactoring would change the code differently as one of them compiles it: each runs the whole analysis alone, and must give the same edits, so another overload, constant, default argument, destructor, exception specification or type in one of them is refused (`sameInEveryTranslationUnit`, which the other refactorings that analyze the code in one translation unit use too); a selection that has, or uses a variable that has, another type in another translation unit that compiles the file, a new name that is written in code that conditional compilation skips, a macro in the selection, a directive or `_Pragma` operator between the start of the function and the selection, and a directive in the body of the class that gets the declaration.
The new function returns `auto` where the type of the selection is `long`, `long long` or their unsigned types with no alias, as arithmetic on `std::size_t` or `std::int64_t` can give here, and another target makes narrower or a different type.
The translation units that compile the file are found by the file's identity on disk, so a header that one of them reads by another name, through a symbolic link, a hard link, or another case of the name on a file system that ignores case, is found too; the tool tells files apart by name, so every refactoring refuses when a translation unit reads the file it analyzes, or a file it edits, by another name, and when it cannot tell which file on disk a file read is. A file it analyzes or edits that has hard links is refused too: on Windows a file's identity is that of its path, which tells hard links apart.
`compile_commands.json` may list a file more than once: commands that differ only in their output file count as one, and several different commands for one file are refused, as the tool parses each file with one command.
**Limitation**: code that only another `compile_commands.json` compiles.
Cases: `refuse/header-included-through-a-symbolic-link`, `refuse/header-included-through-a-hard-link`, `expression/product-of-sizeof-and-size-t`, `refuse/parameter-mode-differs-between-translation-units`, `refuse/types-differ-between-translation-units`, `name/in-conditionally-excluded-code`, `selection/macro-in-selection`, `refuse/pragma-before-selection`, `refuse/class-with-directive-in-body`.

## [H-20](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/hazards.md#h-20-where-code-runs-seen-from-inside): Where code runs, seen from inside

**Refused** by `SelectionAnalysis`: `__func__`, `__PRETTY_FUNCTION__`, `std::source_location::current()`, also in a lambda or a local class in the selection, whose names include the enclosing function's, and in a default argument or a default member initializer, which give the place where they are used; calls that depend on the stack frame, such as `alloca`, `setjmp` and `__builtin_frame_address`, and inline assembly, which can read the stack pointer or the frame.
**Limitation**: stack traces, debuggers and profilers show one more function.
**Limitation**: the name that `typeid(...).name()` gives a local class or a lambda declared in the selection includes the name of the function it is declared in, as its mangled name does, so it names the new function after the change; like the other names that a program reads from itself, it is not accounted for (see [limitations](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/limitations.md#reflection-and-dynamic-access)).
Cases: `selection/function-name`, `refuse/pretty-function-in-a-lambda`, `refuse/source-location-default-member-initializer-in-a-lambda`, `selection/alloca`, `selection/inline-assembly`.

## Adversarial passes

A pass is made by a different model than the one that wrote the checks, which sees the specification, the hazard catalogue and the built tool, but not the source, the tests or this page.

| Date | Attacks | Found |
| --- | --: | --- |
| 2026-12-14 | about 600, and 2,604 random selections | 6 ways for Extract Method to change behavior, each with a case above, and all but the `_Pragma` operator in Extract Non-capturing Lambda / IIFE too: an object destroyed while an exception leaves a function that does not throw (H-15), a local constant that became a parameter (H-9), a variable with no value yet copied into a parameter (H-11), a `_Pragma` operator before the selection (H-10, H-19), a multiplication fused with an addition through a comma or a conditional expression (H-10), and inline assembly (H-20). The name that `typeid(...).name()` gives a local class declared in the selection changes too, which is now a limitation (H-20). Some selections were refused only by the final check, where a precise refusal belongs: a class object copied or moved from a selected lvalue or xvalue, a parameter type that a member type hides at the new place, a member used only in `sizeof` in a lambda, and warnings that `-Werror` turns into errors. |
| 2026-12-14, second pass | the first pass's findings, again, through other forms | 5 ways for Extract Method to change behavior, each with a case above: a variable aliased by the result of an assignment or increment, such as `int &q = ++a` (H-11); a multiplication fused with an addition through `__extension__`, `_Generic`, `__builtin_choose_expr`, `__real__` or `double{...}` (H-10); a member function in a header whose types differ between translation units (H-19); a selection in an argument of `__builtin_constant_p` or an object-size builtin, and the initializer of a variable of const type that clang folds, such as a `const double` array bound (H-9). Checking the other refactorings found the alias in Inline Variable and Extract Variable, and the fused multiplication, the builtins and the folded constant in Extract Variable, Inline Variable and Inline Function; all now refuse. The every-place test then found that a condition clang works out decides whether a branch's multiplication fuses with an addition around the conditional expression (H-10), in Extract Method, Extract IIFE, Extract Variable, Inline Variable and Inline Function; all now refuse. The final check, not a precise refusal, caught: a call right after a keyword, now written after a space, the last statement of a statement expression, a member that `&` makes a pointer to member of, a parameter type declared later in the class, the range of a range-based `for`, and a keyword the tool writes defined as a macro, all now refused. |
| 2026-12-14, third pass | about 590, many with several translation units, C, other language versions and optimization flags | 6 ways for Extract Method to change behavior. A function in a header that several translation units compile was analyzed only as the first in `compile_commands.json` compiles it, so another overload, a by-reference parameter, a temporary, a destructor, a constant, a default argument such as `__builtin_FUNCTION()`, or `noexcept` from a macro in another one was missed (H-19); every refactoring that analyzes the code in one translation unit now runs again in each translation unit that compiles the file, alone, and refuses unless all make the same edits. `__PRETTY_FUNCTION__` and `std::source_location` in a lambda or a local class in the selection, also through a default argument or a default member initializer, and in Inline Function through a default argument (H-20). Translation units compiled as C, where a compound literal lives until the end of its block (H-13) and the value of an assignment to a bit-field promotes as a bit-field (H-10); every refactoring now refuses C. Floating-point arithmetic that `-ffp-contract=fast` or `-ffast-math` lets the optimizer fuse or rearrange across statements, in Extract Method, Extract IIFE and Inline Function (H-10). A class prvalue returned before C++17, which `-fno-elide-constructors` moves (H-10). The final check, not a precise refusal, caught `decltype(auto)` and `auto` in C++11, a block-scope function declaration, an element of a vector type, and functions in a header whose names or bit-fields differ between translation units; all now refused. |
| 2026-12-14, fourth pass | about 380, many with several translation units and spellings of an include | 1 way for Extract Method to change behavior, in every refactoring that matched files the same way: the check that runs a refactoring again in every translation unit that compiles the file matched files by the spelling of their path, so a header included by another case of its name on a file system that ignores case, through a symbolically linked directory or a hard link, or one source file listed twice under two names, was analyzed only as one translation unit sees it (H-19); translation units are now matched to files by the files' identity on disk, and every refactoring refuses when one reads the file it analyzes, or a file it edits, by another name. The final check, not a precise refusal, caught a type written without the leading `::` that a declaration around the new function hides, in parameters, return types, out-of-line members and enumerations; such a type is now written from the global namespace (H-17). An operation on constants that the compiler works out while compiling runs at run time after the change, which only the floating-point environment can observe, without `FENV_ACCESS`; it is a limitation (H-10). Extract Method refused where it need not a file that `compile_commands.json` lists twice, even with the same command; such commands now count as one, and different ones are refused with a message that says so. |

What held in that pass: aliasing and escaping addresses (references, pointers, iterators, implicit calls, address identity); lifetime (temporaries, lifetime extension, destructors, the cleanup attribute); value category and types (lvalue and xvalue results, `decltype(auto)`, `return` and `throw` of locals, unevaluated operands, bit-fields, null pointer constants, string literals, overloads on cv and reference qualifiers, structured bindings, anonymous unions, variable-length arrays, types that can't be named); constants (static and constant initialization, narrowing, arguments of `consteval` functions, `__builtin_constant_p` and the object-size builtins, `constexpr` and `consteval` enclosing functions and lambdas); control flow (`return`, `break`, `continue`, `goto`, labels, `case`, computed `goto`, statement expressions, coroutines, `throw;`); the preprocessor and text (macros, `#pragma`, `#define`, `#if`, `__COUNTER__`, `__LINE__`, `__func__`, `std::source_location`, partial expressions, comments, line splices, raw strings, CRLF, a byte order mark, tabs, non-ASCII text and digraphs); names (collisions across translation units, keywords, reserved names, names that libraries look up by convention, block-scope `using`); classes (placement and access, out-of-line members, inline members in headers, `this`, explicit object parameters, unions, friends, templates); attributes and frame builtins; and edits to several files.
Of the random selections, the tool changed 287, and every changed program behaved as before.

What held in the second pass: callee and member names selected as expressions, `return(...)` in Extract Variable, Remove Dead Assignment, Return from Each Branch and Extract Constant against the same forms, and the reviewer's scenarios with several translation units.
The final check still refuses, where a precise refusal belongs, a string literal selected as the argument of a `const std::string &` parameter (`expression/selection-among-many-features`, found by the every-place test).
The tool sees only the files that `compile_commands.json` compiles and the headers they include; a header that no translation unit includes is not checked, and the tool does not refactor it.

What held in the third pass: aliases and copies (references and pointers kept by callees, `std::tie`, `std::span`, `memcpy`, `reference_wrapper`, structured bindings, `this` aliases, members, array elements); type and value category (`decltype` and `decltype(auto)` in its forms, conditional and comma lvalues, xvalues, implicit conversions, bit-fields in C++, `_Complex`, enumerations, pointer arithmetic); lifetime (temporaries and lifetime extension, destructors at the end of a block, `unique_ptr`, `shared_ptr`, locks, `jthread`, files, `optional`, arrays of class objects, coroutines); constants (static and `constexpr` initialization, array bounds, enumerators, `const` aggregates and floats, `constexpr` and `consteval` functions and lambdas); arithmetic (multiply-add through casts, signs, `__extension__`, statement expressions and complex numbers, `#pragma` before or in the function, `target` attributes); failure (`noexcept` functions, destructors and lambdas, function-try-blocks, `throw;`, operator `delete`); function context (`setjmp`, `vfork`, `getcontext`, `__builtin_return_address`, `alloca`, `va_list`, computed `goto`, sanitizer and optimization attributes); macros (`__COUNTER__`, `__LINE__`, stringizing, `assert`, `#define` in a function); names (`using` in a block, local types, hidden friends, user-defined literals, `requires` and access, conventional and reserved names, keywords); templates (static locals in generic lambdas, function and class templates, local classes in templates); selection shape and text (partial expressions, conditions, `case` bodies, statement expressions, comments, line splices, CRLF, tabs, non-ASCII text, `#ifdef` inside, attributes and declarations around the function); and workspace (headers included twice, unity builds, two commands for one file, a source file no command lists, absolute paths).
The final check still refuses, where a precise refusal belongs, a class object selected as an argument that a by-value parameter copies or moves from, and a member used through `[=]` in a lambda in a member function.
Extract Method refuses where it need not: an identifier that is not ASCII, such as `café`, which the message now says the tool does not support, and a function with an attribute on the line before it, such as `[[nodiscard]]`.

What held in the fourth pass: lifetime and dangling; stack-frame dependence; aliasing and copies; overloads and value category; constants; caller information through converting constructors, aggregates, `new T[n]`, bases, range-based `for`, `operator()` and templates; the preprocessor and text; name binding; placement and classes; and headers and several files through many spellings of an include (`../`, an intermediate header, `-include`, a macro that names the header, `__has_include`, `<h.h>` with `-I.`, `#import`, and an include inside a namespace), and the command line.
The boundaries stay as before: the tool does not see translation units that `compile_commands.json` does not list, or names used only in configurations it does not list.
