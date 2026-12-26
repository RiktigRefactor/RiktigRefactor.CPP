# Inline Function

Inline Function replaces one call of a function with the function's body:

## Before

```cpp
int fence = perimeter(w, h) + 1;
```

## After

```cpp
int width = w;
int height = h;
int fence = (2 * (width + height)) + 1;
```

The function must be a free function or a static method defined in the workspace, whose body is a single `return <expression>;` of a scalar by value, with named scalar by-value parameters that have no default arguments.
Each argument is assigned to a new local named after its parameter, declared before the call's statement, and the returned expression replaces the call, in parentheses where needed.
The definition stays, and only the call under the cursor is inlined.

It refuses when it can't prove that inlining keeps behaviour, for example when:

- the function has a preprocessor directive, so the statement may have other code around it in another configuration;
- the function is a template, an instance method, `constexpr`, `extern "C"`, or defined outside the workspace;
- the body has other statements, returns a converted value or an lvalue, or uses a lambda, `this`, `__func__` or `std::source_location::current()`, also in a default argument or a default member initializer, which gives the place where it is used;
- the returned expression has floating-point arithmetic whose options, from a `#pragma`, differ at the call, or let the compiler fuse or rearrange it with arithmetic in other statements, as `-ffp-contract=fast` and `-ffast-math` do;
- a parameter is a reference, a class object, unnamed, or has a default argument;
- the call may run zero or several times (right operand of `&&` or `||`, branch of `?:`, loop condition), or is not in a block statement (an `else if` condition, namespace scope);
- the statement evaluates something before the call that may depend on an argument;
- the returned expression is a floating-point multiplication and the call is added or subtracted, also through casts, signs, `__extension__`, `_Generic`, a braced initializer such as `double{...}`, a comma and a conditional expression, which the compiler could then fuse into one multiply-add, or the call is in the condition of a conditional expression that gives such a multiplication, which the compiler fuses only when it works out the condition;
- the call is in an argument of `__builtin_constant_p`, `__builtin_object_size` or `__builtin_dynamic_object_size`, where the compiler can prove more about the returned expression written out;
- the call initializes a variable of const type, and the compiler could work out the returned expression, or a parameter is const, so it could then use the variable as a constant even where the language does not make it one;
- the call is in an unevaluated operand such as `sizeof`, or is a whole expression statement with its value discarded;
- a parameter name is already used in the calling function or declared where it can be seen;
- the function is `noexcept` (or has another exception specification) and something in the returned expression could throw, which would end the program in the function and reach a handler where the call is;
- a macro is involved.

After inlining, it re-parses the workspace and checks that the result compiles and that every name binds as before, for example that a global used by the body is not hidden by a local of the caller.

## Command

Preview an Inline Function of the call whose name is at line 12, column 15:

```shell
riktig-cpp inline-function --workspace build/compile_commands.json --file src/foo.cpp --at 12:15 --experimental
```

See [the command line](command-line.md) for the options every command accepts.
