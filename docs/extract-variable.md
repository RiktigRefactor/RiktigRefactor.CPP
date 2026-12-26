# Extract Variable

Extract Variable declares a new local variable for a selected expression, immediately before the statement that holds it, and replaces the expression with the variable:

## Before

```cpp
return price * qty + shipping;
```

## After

```cpp
auto subtotal = price * qty;
return subtotal + shipping;
```

The declaration uses `auto`, has the same indentation as the statement, and is in the same block.
Comments inside the selection move with it.
The selection must be exactly one expression, and the `newName` option gives the name of the variable.

Only a scalar value (a number, an enumerator, a pointer or a bool) in a function body is supported, and only where the statement evaluates the expression exactly once.
It does not look for other occurrences of the expression.

It refuses when it can't prove that the variable keeps behavior, for example when:

- the function has a preprocessor directive, so the statement may have other code around it in another configuration;
- the selection is not one complete expression (such as `b + c` out of `a + b + c`), is in a macro argument, or contains a preprocessor directive;
- the expression might run zero or several times: the right operand of `&&` or `||`, a branch of `?:`, a loop condition, or after a `case` label;
- something the statement evaluates earlier, such as an earlier operand, an argument or the object of a member call, may depend on the expression;
- there is no place for a declaration: an `else if` condition, an unbraced body, a statement that shares its line with another, a static local or a global initializer, a default argument, or a template;
- the expression is in the initializer of a local constant, which is evaluated at compile time, where a variable would not be, or of a variable of const type whose value the compiler can work out, which clang uses as a constant even where the language does not make it one, as a `const double` in an array bound;
- the expression is in an argument of `__builtin_constant_p`, `__builtin_object_size` or `__builtin_dynamic_object_size`, which answer what the compiler can prove about it there, and it can prove less about a variable;
- the expression is not evaluated (`sizeof`, `decltype`) or is a whole statement whose value is discarded;
- the expression is a class object, an lvalue, the literal `0`, or an argument for a reference parameter, where a variable could change overload resolution or lifetime;
- the expression is a floating-point multiplication that the addition or subtraction around it could fuse with into one multiply-add, rounded once, also through casts, signs, `__extension__`, `_Generic`, `__builtin_choose_expr`, `__real__`, a braced initializer such as `double{...}`, a comma and a conditional expression, or is in the condition of a conditional expression that gives such a multiplication, which the compiler fuses only when it works out the condition;
- the name is not a valid identifier, is already used in the function, hides a global, a field or something a nested lambda uses, or is a macro;
- the result would not compile, or a name in the selection would bind to something else.

After extracting, it re-parses the workspace and checks that the result compiles and that every name binds as before.

## Command

Preview an Extract Variable of the text from line 12, column 19 up to (not including) column 30, naming the variable `subtotal`:

```shell
riktig-cpp extract-variable --workspace build/compile_commands.json --file src/foo.cpp --from 12:19 --to 12:30 --new-name subtotal --experimental
```

See [the command line](command-line.md) for the options every command accepts.
