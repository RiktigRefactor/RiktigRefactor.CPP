# Remove Dead Assignment

Remove Dead Assignment deletes an assignment statement `name = value;`, or a declaration `T name = value;`, of a local variable that is never read.
It only does so when evaluating the value has no effect and cannot fail.

```cpp
// Before
int doubled(int n) {
    int scratch = 0;
    scratch = 42;
    return n * 2;
}

// After
int doubled(int n) {
    int scratch = 0;
    return n * 2;
}
```

Put the cursor on the assigned name to delete that assignment; other plain assignments to the same variable stay.
Put the cursor on the declared variable to delete its declaration, which only works when the variable is never used at all.

The analysis ignores control flow: a variable counts as read when any other reference to it exists in its function, whatever the order.
Reading, compound assignment, `++`, taking the address, binding a reference, naming it in `decltype` or `sizeof`, and any lambda capture all count.

A value without effects is a literal, a constant or enumerator, `sizeof`, an unsigned, bitwise or comparison operation, signed arithmetic that is a compile-time constant, a conversion between scalar types, or a read of an initialized non-volatile scalar local or parameter.

## What it refuses

It refuses, with a refusal code, when it can't prove that deleting the statement keeps behavior.

- `no-symbol`: the cursor is not on a variable.
- `not-a-dead-assignment`: the cursor is on a read or on something that is not a plain assignment, or the variable is a parameter, a reference, `volatile`, static, thread-local or global, or is declared without a value.
- `variable-is-read`: the variable is read, modified, borrowed or captured elsewhere, is named through a macro, or is spelled where the tool cannot tell what it refers to.
  A declaration is also kept while any other assignment exists.
- `value-has-effect`: the variable has a class type (its constructors, destructor and `operator=` may have effects), or the value could do something or fail: a call, `++`, a dereference, a read of a global or of an uninitialized variable, signed arithmetic that may overflow, division, a shift, an array index.
- `comment-would-be-lost`: the statement has a comment, follows a comment line, or shares its line with other code.
- `unsupported-context`: the statement is not directly in a block (an unbraced `if` body, a `for` header, a label), the declaration declares several names, or translation units see the statement differently.
- `macro-involved`: the statement or the function is written with a macro.
- `preprocessor-region`: the function contains a preprocessor directive.
- `template-involved`: the variable is in a template.
- `would-introduce-errors` and `binding-would-change`: the re-parsed result does not compile, or a name binds differently.

After deleting, it re-parses the workspace and checks that the result compiles and that every name binds as before.
Whole lines are deleted, so the indentation and line endings of the neighbouring lines stay.

## Command

Preview removing the assignment whose target is at line 12, column 9:

```shell
riktig-cpp remove-dead-assignment --experimental --workspace build/compile_commands.json --file src/foo.cpp --at 12:9
```

See [the command line](command-line.md) for the options every command accepts.
