# Extract Constant

Extract Constant moves a selected literal out of a function body into a named `constexpr` variable, and writes the name in place of the literal:

## Before

```cpp
int minutes(int seconds) {
    return seconds / 60;
}
```

## After

```cpp
constexpr int seconds_per_minute = 60;

int minutes(int seconds) {
    return seconds / seconds_per_minute;
}
```

The selection must cover exactly one number, character, boolean or string literal; a sign on a number is allowed.
The constant is declared at namespace scope, right before the outermost declaration (function or class) that holds the function.
In a header it is `inline constexpr`, so every translation unit shares one definition.
A string literal becomes a `constexpr char` array.

It refuses when it can't prove that the extraction keeps behavior, for example when:

- the name is not a valid identifier, or is spelled anywhere in the translation unit's files, is a macro, or is already declared where the constant would go;
- the selection is not a single literal, or is a larger expression such as `60 * 60`, or a mutable or aggregate literal;
- the literal is not inside a function body (a global initializer, default argument or member initializer), or is in a template;
- the literal's context depends on it being a literal: a reference parameter, `sizeof`, an array bound, a template argument, or a null pointer constant `0`;
- an attribute sits right above the declaration the constant would be placed before;
- the declaration holding the literal is written with a macro.

After extracting, it re-parses the workspace and checks that the result compiles and that every name binds as before.
Replacing several occurrences of the same literal at once is not supported.

## Command

Preview an Extract Constant of the literal from line 12, column 19 up to (not including) column 21:

```shell
riktig-cpp extract-constant --workspace build/compile_commands.json --file src/foo.cpp --from 12:19 --to 12:21 --new-name seconds_per_minute --experimental
```

See [the command line](command-line.md) for the options every command accepts.
