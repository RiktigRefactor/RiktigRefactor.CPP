# Unroll Loop

Replaces a `for` loop that runs a small, known number of times (1 to 10) with one block per iteration.
Each block declares a fresh copy of the loop variable and then runs the body unchanged, so uses of the variable behave as before.

```cpp
// Before
for (int i = 0; i < 3; ++i) {
    out += std::to_string(i);
}

// After
{
    int i = 0;
    out += std::to_string(i);
}
{
    int i = 1;
    out += std::to_string(i);
}
{
    int i = 2;
    out += std::to_string(i);
}
```

Two kinds of loop are supported:

- a counting loop such as `for (int i = 0; i < 3; ++i)`, with integer-literal start, limit and step (`++`, `--`, `+=`, `-=`; comparisons `<`, `<=`, `>`, `>=`, `!=`), whose body only reads the counter;
- a range-based `for` over a braced list of literals, such as `for (auto n : {1, 2, 3})` (this needs `#include <initializer_list>`).

The refactoring only unrolls; it does not simplify code that the known values make constant.

It refuses when it can't prove that unrolling keeps behaviour, for example when:

- the cursor is not on a loop, or the loop is not one of the supported forms (a non-literal limit, a reference loop variable);
- the loop runs fewer than 1 or more than 10 times;
- the body assigns the counter, takes its address, binds a reference to it, or captures it by reference;
- the body has a lambda or declares a class or enumeration, which would be a different type in each copy, with its own instantiations of templates;
- the body has a `break` or `continue` that leaves the loop, or a `goto`, label or `case` that would be repeated;
- the body declares a static local, uses `__LINE__` or `__COUNTER__`, contains a preprocessor directive or uses a coroutine keyword;
- the loop is in a template, is the unbraced branch of an `if` or similar, shares its lines with other code, or has a comment in its header.

After unrolling, it re-parses the workspace and checks that the result compiles.

## Command

Preview an Unroll Loop of the loop whose header is at line 12, column 5:

```shell
riktig-cpp unroll-loop --workspace build/compile_commands.json --file src/foo.cpp --at 12:5 --experimental
```

The cursor can be anywhere on the loop header, from the `for` keyword up to the body's opening brace.
There are no options.
See [the command line](command-line.md) for the options every command accepts.
