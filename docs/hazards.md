# Hazards

How Extract Method answers every entry of the [hazard catalogue](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md).
The other refactorings have no answers here yet.

- **Cannot arise**, **Refused**, **Preserved** and **Limitation** are the kinds of answer the catalogue defines.
- Test cases are directories under `tests/cases/extract-method`.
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

**Cannot arise**: no string names a C++ function at run time.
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
In a `constexpr` function, a variable declared without a value is passed by reference, since a constant evaluation can't copy it.
**Refused**: a selection that must be a constant expression (a `case` label, an array bound), the initializer of a constant when the new function is not `constexpr`, a constant that the selection names without needing its definition, and `__builtin_constant_p` and the object-size builtins, which answer whether the compiler knows a local constant where they are called.
A selection that could be a constant is also **Refused** when a compiler might reject the new function as `constexpr`, because all paths use what is evaluated only as an extension, or reach a call of a function that is not `constexpr` under a condition the compiler knows.
`verify` checks that no variable of the workspace lost its constant initialization.
**Limitation**: the call uses up one more level of the compiler's limit on nested `constexpr` calls, so a recursion that is just within the limit can exceed it; `verify` sees that only for Clang's limit and for the variables of the workspace.
A variable declared before the selection that is used in what the compiler evaluates (an array bound, a template argument, the initializer of a selected constant) is **Refused**, since the parameter that takes its place is not a constant.
A constant in a returned braced list, which could be narrowed only as a constant, is **Refused**.
The compiler rejects whatever else stops being a constant.
Cases: `constant-evaluation/*`, `tail-return/constant-in-returned-braces`, `tail-return/constexpr-function-with-a-call-that-is-not`, `context/constexpr-used-in-constant-initializer`, `context/consteval-function`, `lambda/uses-lambda-parameters`, `lambda/calls-function-that-is-not-constexpr`, `refuse/initializer-of-constant`, `selection/case-label`, `selection/constant-needs-no-definition`, `selection/builtin-constant-p-of-a-local-constant`.

## [H-10](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-10-arithmetic-context): Arithmetic context

**Preserved**: parameter and return types are the types of the variables and of the selection, so nothing is converted, and `verify` compares the types.
A selection that returns converts its operands to the enclosing function's return type, which the new function has too; a deduced type that depends on the target is **Refused**.
A `#pragma` that could set the floating-point mode differently for the new function is **Refused**, and so is a floating-point multiplication that an addition or subtraction around it could fuse with into one multiply-add, also through casts and signs.
**Limitation**: a compiler that contracts or widens floating-point arithmetic within one expression in other ways may do so differently across the call; the standard allows either result.
Cases: `tail-return/converted-to-the-return-type`, `tail-return/deduced-type-depends-on-the-target`, `expression/arithmetic`, `refuse/pragma-before-function`, `refuse/pragma-before-selection`, `selection/multiplication-contracted-with-addition`, `selection/multiplication-contracted-through-a-cast`, `selection/cast-of-multiplication-contracted-with-addition`.

## [H-11](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-11-copies-of-values): Copies of values

**Preserved**: only scalars that the selection only reads and nothing aliases are copied; every other variable is passed by reference, and a variable that the result refers to always is.
A class prvalue is returned without a copy.
**Refused**: `throw x;` and, in a selection that returns, `return x;` of a variable passed by reference, which the enclosing function moved from or built in place, unless it is a trivially copyable aggregate, whose copy is the same as a move, and nothing could have kept its address; a class returned before C++17; and a returned local whose moves could be observed, when an earlier `return` can keep the compiler from building it in place.
Cases: `tail-return/returned-outer-variable-is-moved`, `tail-return/returns-an-outer-aggregate`, `tail-return/returns-an-outer-aggregate-that-refers-to-itself`, `tail-return/returns-an-outer-aggregate-that-can-only-be-moved`, `tail-return/throws-an-outer-aggregate`, `tail-return/thrown-outer-variable-is-moved`, `selection/thrown-outer-variable-is-moved`, `selection/thrown-outer-variable-in-an-expression-is-moved`, `tail-return/returned-scalar-chooses-a-move-constructor`, `tail-return/earlier-return-keeps-a-move`, `expression/class-prvalue`, `expression/aliased-variable-passed-by-reference`, `expression/whole-selection-is-a-variable`, `expression/writes-variable`, `statements/several-writes`.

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

**Refused**: a new name that is written in code that conditional compilation skips, a macro in the selection, a directive between the start of the function and the selection, and a directive in the body of the class that gets the declaration.
The new function returns `auto` where the type of the selection is `long`, `long long` or their unsigned types with no alias, as arithmetic on `std::size_t` or `std::int64_t` can give here, and another target makes narrower or a different type.
**Limitation**: code that only another `compile_commands.json` compiles.
Cases: `expression/product-of-sizeof-and-size-t`, `name/in-conditionally-excluded-code`, `selection/macro-in-selection`, `refuse/pragma-before-selection`, `refuse/class-with-directive-in-body`.

## [H-20](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/behavior-change-hazards.md#h-20-where-code-runs-seen-from-inside): Where code runs, seen from inside

**Refused** by `SelectionAnalysis`: `__func__`, `std::source_location::current()`, calls that depend on the stack frame, such as `alloca`, `setjmp` and `__builtin_frame_address`, and inline assembly, which can read the stack pointer or the frame.
**Limitation**: stack traces, debuggers and profilers show one more function.
Cases: `selection/function-name`, `selection/alloca`, `selection/inline-assembly`.
