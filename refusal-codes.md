# Refusal codes

The C++ tool defines its own refusal codes; the [specification](https://github.com/RiktigRefactor/riktigrefactor.spec) does not list any, except `internal-verification-failed`.
This file is the source of truth for them, and `src/riktig/RefusalCodes.h` defines them in code.
Codes are stable, and messages may change.
A new code is listed in the release notes.

| Code | Meaning |
|---|---|
| `workspace-does-not-compile` | A translation unit in `compile_commands.json` has a compile error, so its bindings can't be trusted. |
| `invalid-location` | The file can't be read, or the position is not in it. |
| `no-symbol` | There is no renameable symbol at the cursor. |
| `ambiguous-symbol` | The identifier at the cursor refers to more than one symbol, such as an overload set in a `using` declaration. |
| `not-renameable` | The symbol can't be renamed: it is declared outside the workspace, overrides a member declared there, is `main`, has C language linkage, is not named by an identifier (operators, conversion functions), or is related to a declaration with another name. |
| `invalid-identifier` | The new name is not an identifier, is a keyword or alternative token, is reserved (contains `__` or starts with `_` and an uppercase letter), or is the old name. |
| `conflicting-declaration` | The renamed symbol would become the same entity as an existing one, for example a function with external linkage defined in another translation unit. |
| `would-introduce-errors` | After the rename, a translation unit would not compile. |
| `binding-would-change` | After the change, a reference would bind to a different declaration, a declaration would override or specialize something else, or a new binding would appear. |
| `macro-involved` | Rename: a macro refers to the symbol, the old or new name is a macro, or a name is used in a macro argument or a preprocessor directive. Extract IIFE: the selection uses a macro or contains a directive. |
| `preprocessor-region` | The old or new name appears in a region that conditional compilation skips, or the Extract IIFE selection contains one. |
| `unsupported-reference` | The old or new name appears where the tool does not know what it refers to, such as a dependent name in a template that is never instantiated; or a call the tool can't rewrite, such as one through an overloaded `operator->` or one nested in another rewritten call's receiver. |
| `reference-outside-workspace` | Code outside the workspace refers to the symbol by name, for example a standard algorithm calling a user `swap` through argument-dependent lookup. |
| `invalid-selection` | Extract IIFE: the selection is not exactly one expression or whole statements of one block, or is a braced initializer list. |
| `unsupported-context` | Extract IIFE: the selection is not in a function body, is in a template or generic lambda, in a constant expression (such as a `case` label or `if constexpr` condition), in the initializer of a static or `constexpr` variable, or has a literal spanning lines that re-indenting would change. |
| `non-local-control-flow` | Extract IIFE: `return`, `break`, `continue`, `goto`, a label, or a `case` label would cross the boundary of the lambda. |
| `contains-coroutine-keyword` | Extract IIFE: the selection contains `co_await`, `co_yield` or `co_return`, or is in a coroutine. |
| `type-not-nameable` | Extract IIFE: the type of a variable that would become a parameter can't be written out (a lambda, unnamed or local type), a structured binding crosses the boundary, or the expression is a cv-qualified class prvalue. |
| `target-typed-expression` | Extract IIFE: the expression's meaning depends on how it is used, such as a null pointer constant `0`, a string literal initializing an array, or a function name or overload set. |
| `temporary-lifetime` | Extract IIFE: the expression creates a temporary that would be destroyed when the lambda returns instead of at the end of the full-expression, and that is observable (a non-trivial destructor, or a result that could refer to it). |
| `destructor-timing` | Extract IIFE: a variable declared in the selected statements would be destroyed when the lambda returns, before the rest of its block runs. |
| `declaration-escapes` | Extract IIFE: something declared in the selected statements is used after them. |
| `captured-variable` | Extract IIFE: a variable crossing the boundary is captured by a lambda in the selection, or by the lambda enclosing the selection. Extract object from arguments: a lambda captures a grouped parameter explicitly. |
| `function-name-observed` | Extract IIFE: the selection uses `__func__`, `__PRETTY_FUNCTION__`, or `std::source_location::current()`, whose value would name the lambda. |
| `unevaluated-operand` | Extract IIFE: the selection is an unevaluated operand, or uses a variable crossing the boundary in one (such as `decltype`), where the parameter's reference type would show. |
| `bit-field` | Extract IIFE: the expression is a bit-field, which a lambda can't return by reference. |
| `not-an-instance-method` | Make method static: the symbol is not an instance member function named by an identifier (a constructor, destructor, conversion function, operator, or static member). |
| `virtual-dispatch` | Make method static, Extract object from arguments: the method is virtual or overrides another, so calls dispatch on the receiver's dynamic type, and its overrides would have to change together. |
| `template-involved` | The function, variable, source or target is a template or a member of one, or a template instantiation refers to it; other instantiations could call something else. |
| `unsupported-method` | Make method static: the method is `volatile`, ref-qualified, deleted, defaulted, a member of an unnamed class, named in a friend declaration, starts with an attribute, or its parameter list is not written out. |
| `member-function-pointer` | Make method static, Convert static method to instance method, Extract object from arguments: the function is used other than by calling it, such as `&Order::total`, whose type would change. |
| `receiver-not-lvalue` | Make method static: a non-`const` method is called on a temporary, which a non-`const` reference parameter can't bind. |
| `evaluation-order` | The change would let expressions be evaluated in another order, and the tool can't show they are independent. |
| `receiver-captured` | Make method static: a lambda in the method captures `this` explicitly or by copy. Convert static method to instance method: a lambda captures the receiver parameter explicitly or by copy. |
| `declared-outside-workspace` | The function or variable is declared outside the workspace. |
| `name-collision` | A new name (such as the receiver parameter, or Extract object from arguments' type, which must be new in every workspace file, and parameter) is already used where it would be declared, or the target (or a base class of it) already has a member with the moved member's name, other than overloads of a function. |
| `unsupported-option` | An option value the tool does not implement yet, such as Make method static's `pass: "members"`. |
| `not-a-static-member` | Move static member: the symbol is not a static member function or data member, or a namespace-scope function or variable. |
| `invalid-target` | Move static member: the target is not a class or namespace declared in the workspace and visible where the member is declared and used, or is the member's current container, or is a local class. |
| `unsupported-target` | Move static member: the move is between a class and a namespace, or the target namespace has no block in the file of the declaration. Convert static method to instance method: the function is not a static member of the receiver's class. |
| `dynamic-initialization` | Move static member: the variable is not `constexpr`, so when it is initialized depends on where it is defined. |
| `unsupported-member` | Move static member: the member is `main`, has C language linkage, is deleted, is named in a friend declaration, or is declared more than once (except a static member function's out-of-line definition). |
| `discarded-expression` | Move static member: a reference reaches the member through an expression that may have an effect (`make().member`), which the qualified name would no longer evaluate. |
| `invalid-parameter` | Convert static method to instance method, Extract object from arguments: the function has no parameter with a given name, a name is given twice, or none is given. |
| `unsupported-parameter` | Convert static method to instance method: the receiver parameter is not a reference to a class (a pointer, a copy), is `volatile`, or has a default argument. Extract object from arguments: a grouped parameter is a reference, array, function pointer, `volatile`, unnamed in the definition, or has a non-trivial destructor (a member is destroyed at another time). |
| `receiver-conversion` | Convert static method to instance method: a call's receiver argument is converted to the class (such as by a converting constructor), which would happen at another time or not at all. |
| `non-contiguous-parameters` | Extract object from arguments: the grouped parameters are not next to each other. |
| `unsupported-default` | Extract object from arguments: a grouped parameter's default argument is not a constant, so as a default member initializer it would look names up in another scope. |
| `not-an-unrollable-loop` | Unroll loop: the cursor is not on the header of a counting loop over integer literals or a range-for over a braced list of literals. |
| `iteration-count` | Unroll loop: the loop runs no times or more than 10 times. |
| `loop-variable-modified` | Unroll loop: the body assigns the counter, takes its address, binds a reference to it, or a lambda captures it by reference. |
| `not-a-returned-variable` | Return from each branch: the cursor is not on the variable of a `return` that follows an `if`, or on the target of an assignment that ends one of its branches. |
| `branch-does-not-assign` | Return from each branch: a branch does not end with a plain assignment to the variable, there is no `else`, or the chain is nested or `if constexpr`. |
| `not-a-local-variable` | Return from each branch: the variable is not a scalar local or by-value parameter of the function (a reference, static, or captured one). |
| `return-type-differs` | Return from each branch: the function's return type is not the variable's type. |
| `variable-observable` | Return from each branch: the variable is used other than by reading it or assigning it with `=`, so its address or a lambda could observe it after the return. |
| `evaluation-count` | Extract variable, Inline function: the expression or call may run zero or several times in its statement (right operand of `&&` or `||`, branch of `?:`, loop condition, `else if` condition). |
| `not-a-literal` | Extract constant: the selection is not a number, character, boolean or string literal. Replace parameter with value: a call passes something other than a literal. |
| `no-calls` | Replace parameter with value: nothing calls the function, so there is no value to substitute. |
| `different-values` | Replace parameter with value: the calls do not all pass the same literal, of the same type. |
| `body-not-simple` | Inline function: the function's body is not a single `return` of a scalar value. |
| `return-conversion` | Inline function: the returned expression is converted or is an lvalue, so the call and the expression differ in type or value category. |
| `signature-differs` | Replace duplicate method: the two functions differ in return type, parameter types, exception specification, specifiers or attributes. |
| `not-equivalent` | Replace duplicate method: the bodies are not identical after binding, or use a construct the tool cannot compare. |
| `internal-verification-failed` | The tool's own check of its result failed. This is a bug in the tool; please report it. |

## Existing codes used by the newer refactorings

- `invalid-selection`, `invalid-identifier`, `name-collision`, `macro-involved`, `preprocessor-region`, `unsupported-context`, `template-involved`, `unevaluated-operand`, `discarded-expression`, `target-typed-expression`, `evaluation-order`: Extract variable, Extract constant and Inline function use them as Extract IIFE does for selections, and as Rename does for names.
- `would-introduce-errors`, `binding-would-change`: the re-parse of the result does not compile, or a name binds differently.
- `member-function-pointer`, `virtual-dispatch`, `unsupported-method`, `unsupported-parameter`, `unsupported-default`, `declared-outside-workspace`, `reference-outside-workspace`, `invalid-parameter`: Replace parameter with value, Inline function and Replace duplicate method use them as Extract object from arguments does.
- `invalid-target`, `unsupported-target`: Replace duplicate method: the two functions are the same, or are in different namespaces.
