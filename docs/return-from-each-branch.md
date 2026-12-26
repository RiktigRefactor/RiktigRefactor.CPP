# Return from Each Branch

Return from Each Branch turns the assignments that end the branches of an `if` / `else if` / `else` chain into `return` statements, and deletes the `return` that follows the chain:

## Before

```cpp
int score(int points, bool bonus) {
    int result = 10;
    if (points < 5) {
        result = points;
    } else if (bonus) {
        result = result + points * 2;
    } else {
        result = points;
    }
    return result;
}
```

## After

```cpp
int score(int points, bool bonus) {
    int result = 10;
    if (points < 5) {
        return points;
    } else if (bonus) {
        return result + points * 2;
    } else {
        return points;
    }
}
```

Each branch must end by assigning the same scalar local variable (or by-value parameter) with a plain `=`, and the statement right after the `if` must be `return variable;`.
Other assignments to the variable stay, including earlier ones that a branch still reads.
The value's text is kept as it is, including line breaks.
Follow it with Inline Variable or Remove Dead Assignment to remove what is left over.

It refuses when it can't prove that the change keeps behaviour, for example when:

- the function has a preprocessor directive, so the statement may have other code around it in another configuration;
- the cursor is not on the returned variable or on the target of a branch's last assignment;
- the `if` has no `else`, a branch ends with anything other than a plain `=` assignment (a compound assignment, `++`, another statement), the `else` holds a nested `if` block, or the `if` is `if constexpr`;
- the variable is not a scalar local variable: it is a reference, a `static` local, a global, or of class type;
- the function's return type differs from the variable's type, so the conversion could change;
- the variable is used other than by reading it or assigning it with `=`: its address is taken, or a lambda captures it, so something could observe it after the return value is computed;
- the function is a template or a member of one, or an assignment or the `return` is written with a macro;
- the `return` shares its line with other code.

After the change, it re-parses the workspace and checks that the result compiles.

## Command

Preview a Return from Each Branch with the cursor on the variable in the `return` statement at line 12, column 12:

```shell
riktig-cpp return-from-each-branch --workspace build/compile_commands.json --file src/foo.cpp --at 12:12 --experimental
```

See [the command line](command-line.md) for the options every command accepts.
