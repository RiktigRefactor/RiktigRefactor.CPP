# Inline Variable

Inline Variable replaces every use of a local variable with the value it was initialized with, and deletes the declaration.
The cursor can be on the declaration or on any use.

```cpp
// Before
int sum = a + b;
int doubled = sum * 2;

// After
int doubled = (a + b) * 2;
```

The value is parenthesized unless it is a literal, a name, a call, a member or element access, or the syntax around the use already delimits it (a call argument, a `return` operand, an initializer, a condition or parentheses).
The variable must be declared by a plain `T x = value;` or `auto x = value;` (optionally `const`) of a number, character, boolean, enumeration or pointer type, directly in a block, alone on its line, and its uses must only read it.
The value's own type must be the variable's type, so no conversion is involved.

Two kinds of initializer are accepted:

- A stable one: something the compiler can evaluate as a constant (a literal, an enumerator, a constant global, `sizeof`, a `constexpr` call), or a read of a local or parameter of scalar type that nothing assigns, aliases (also through the result of assigning or incrementing it) or captures after the declaration.
  Each use gets a copy, however many there are.
- Any other initializer, such as a call or a read of a global, when there is exactly one use, in the statement right after the declaration, and moving the evaluation there can't be observed.
  The rules are those of Extract variable: it is evaluated exactly once, not after `&&`, `||` or in a `?:` branch, not in a loop condition, lambda or `else if`, and nothing the statement evaluates before it may depend on it.

After inlining, it re-parses the workspace and checks that the result compiles and that every name in the copied value still binds to the same declaration at each use.

## Refusals

It refuses, among others, when:

- the cursor is not on a local variable, or the variable is never used (`no-symbol`);
- the variable has no initializer, or is assigned, incremented, has its address taken or is bound to a reference (`not-assigned-once`);
- the initializer is converted to the variable's type, uses parentheses or braces, may be a null pointer constant (`0`), or the variable is not a scalar (`target-typed-expression`);
- the value is not stable and there are several uses, the single use is not in the next statement, or the initializer reads a volatile object (`value-not-stable`);
- something evaluated earlier in the use's statement may depend on the moved value (`evaluation-order`), or the use may run zero or several times (`evaluation-count`);
- the variable is volatile, static, thread-local, `constexpr`, a reference or has attributes, shares its line with other code, is declared with other variables, is in a `for` header, or is used in a lambda or in an argument of `__builtin_constant_p` or an object-size builtin, or a use initializes a variable of const type and the value is one the compiler can work out, which would let clang use that variable as a constant, or the value is a floating-point multiplication that an addition or subtraction at a use could fuse with into one multiply-add, also through casts, signs, `__extension__`, `_Generic`, a braced initializer such as `double{...}`, a comma and a conditional expression, or a use is in the condition of a conditional expression that gives such a multiplication, which the compiler fuses only when it works out the condition (`unsupported-context`);
- a use is in `sizeof`, `decltype`, `noexcept` or `typeid` (`unevaluated-operand`);
- the declaration, the initializer or a use involves a macro, or the block has a preprocessor directive (`macro-involved`, `preprocessor-region`);
- a comment on the declaration would be deleted (`comment-would-be-lost`);
- the initializer creates a temporary with a destructor, or binds a reference to a temporary (`destructor-timing`, `temporary-lifetime`);
- the variable is in a function template (`template-involved`), or in an instantiated one (`ambiguous-symbol`);
- a name in the copied value would find another declaration at a use (`binding-would-change`), or the result would not compile (`would-introduce-errors`).

## Command

Preview inlining the variable at line 12, column 9:

```shell
riktig-cpp inline-variable --experimental --workspace build/compile_commands.json --file src/foo.cpp --at 12:9
```

See [the command line](command-line.md) for the options every command accepts.
