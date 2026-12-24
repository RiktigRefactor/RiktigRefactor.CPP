# Introduce Guard Clause

Introduce Guard Clause inverts an `if` that has no `else` and is the last statement of a body, so it leaves early, and un-nests what was its body.

```cpp
// Before
void ship(bool paid) {
    check();
    if (paid) {
        send();
        notify();
    }
}

// After
void ship(bool paid) {
    check();
    if (!paid) return;
    send();
    notify();
}
```

Inside the body of a `for`, range-based `for`, `while` or `do` loop the guard is `continue` instead of `return`.
A `continue` in a `do` loop goes to its condition, and in a `for` loop to its increment, as reaching the end of the body did.

The condition is negated like this:

- `!x` becomes `x`, and `!(a && b)` becomes `a && b`.
- An identifier, call, member access, element access, parenthesized expression or `this` gets a leading `!`.
- Any other condition gets `!(...)`.
- Comparisons are never inverted, so `a < b` becomes `!(a < b)`, not `a >= b`, which differs when a value is NaN.

The body is dedented by one level, in the style of the file (tabs or spaces), and line endings are kept.
Locals declared in the body now belong to the enclosing block, which ends at the same moment, so they are destroyed in the same order.

## Input

The cursor is on the `if`, in its header or condition.
The `if` has no `else`, is directly in a block, and is the last statement of that block.
The block is the body of a function, constructor or destructor that returns `void`, or the body of a loop.
The condition has a scalar type: bool, integer, floating point, enumeration or pointer.
The `if` starts its line, its body has braces that are alone on their lines (the opening brace may be at the end of the `if` line), and the body is not empty.

## What is refused

It refuses when it can't prove that the rewrite keeps behavior.

| Code | Reason |
| --- | --- |
| `no-guard-form` | The cursor is not on an `if` without `else` that is the last statement of a block, or the block is not the body of a loop or of a void function: a function returning a value (including `main`), a `try` or function-try-block, a `switch`, a nested block, the body of another `if`, or an `else if`. |
| `unsupported-context` | The `if` is `constexpr` or `consteval`, declares a variable in its header (`if (int x = f())` or an init-statement), has a condition of class type or an overloaded `operator!` (the negation would call a different operator), is in a lambda, is in a function with a label or `goto`, or the function has a deduced return type. |
| `template-involved` | The function is a template or a member of one. |
| `contains-coroutine-keyword` | The function is a coroutine. |
| `macro-involved` | The `if` header contains a macro, a brace is written by a macro, or the body uses `__LINE__` or `__COUNTER__` and removing a brace line would change it. |
| `preprocessor-region` | A preprocessor directive is inside the `if` or between it and the end of its block, so another configuration may have code after it. |
| `unsupported-layout` | The `if` has a comment in its header or next to its braces, does not start its line, has no braces or an empty body, a brace shares its line with other text, or the body has a raw string, a string spanning lines or a line continuation that un-indenting would change. |
| `would-introduce-errors` | The rewritten code does not compile, for example because a local declared in the body would clash with a parameter, another local of the block, or a loop variable. |
| `binding-would-change` | After un-nesting, a name binds to something else. |

After the rewrite, it re-parses the workspace and checks that it compiles and that every name binds as before.

## Not yet supported

An `if` followed by a `return`, `throw`, `break` or `continue` could get a copy of that statement as its guard.
An `else` branch that ends in a jump could be removed.
Both are refused with `no-guard-form` for now.

## Command

Preview the change with the cursor on the `if` at line 12, column 5:

```shell
riktig-cpp introduce-guard-clause --workspace build/compile_commands.json --file src/foo.cpp --at 12:5 --experimental
```

See [the command line](command-line.md) for the options every command accepts.
