# Extract Non-capturing Lambda / IIFE

Extract Non-capturing Lambda / IIFE wraps a selected expression, or whole statements of one block, in an immediately-invoked lambda:

```cpp
// Before
auto total = price * qty;

// After
auto total = [](double price, int qty) { return price * qty; }(price, qty);
```

Local variables used in the selection become parameters with the same names.
A variable is passed by value only when it is a scalar that the selection only reads, that has a value from its declaration, and that the function never aliases (no address taken, no reference bound to it, also through the result of assigning or incrementing it, no lambda capturing it by reference); otherwise it is passed by reference, so writes and object identity are kept, and a variable that may have no value yet is not read by copying it.
Members are reached through `[this]`.
An lvalue or xvalue expression returns `decltype(auto)`, so assigning to the result or taking its address works as before.
Selected statements are re-indented one level inside the lambda's braces.
A lambda right after `[`, as in a subscript, also with a comment between them, is parenthesized, since `[[` would begin an attribute.

It refuses when it can't prove that wrapping keeps behavior, for example when:

- the selection contains `return`, `break` or `continue` leaving it, `[[fallthrough]]` to a `case` label outside it, `goto`, `asm goto`, a label, or `co_await`;
- the expression creates a temporary that the lambda would destroy earlier while something could still refer to it (also one that a call in it could keep the address of, unless the expression is a whole full-expression, and a class object whose constructor or member function sees `this`), or constructs, by code that could keep its address, an object of a type that can be returned in registers as a copy, or a selected statement declares a variable whose destructor would run, or that a pointer or reference (also one its constructor keeps) could still refer to when its lifetime ends, before the rest of its block;
- the enclosing function does not throw (`noexcept`, `throw()` or `__attribute__((nothrow))`) and the selection has an object with a destructor, which an exception would destroy while leaving the lambda, where before the program ended without destroying it;
- `throw` moves from a variable that would become a parameter, which, as a reference, it would copy instead;
- a selected statement declares the name of a variable that the selection uses before it, which would redeclare its parameter;
- the selected statements end a statement expression, whose last statement gives it its value;
- something declared in the selected statements, also an enumerator of an unscoped enumeration, is used after them, or a selected `using` declaration or directive does not end its block;
- the expression is a null pointer constant `0`, a lambda expression, a function name, a member that `&` makes a pointer to member of, a string literal initializing an array, a throw-expression in a conditional expression, or a variable or member whose declared type `decltype(auto)` deduces;
- the expression is a floating-point multiplication that the addition or subtraction around it could fuse with into one multiply-add, also through casts, signs, `__extension__`, `_Generic`, `__builtin_choose_expr`, `__real__`, a braced initializer such as `double{...}`, a comma and a conditional expression, or is in the condition of a conditional expression that gives such a multiplication, which the compiler fuses only when it works out the condition;
- the selection uses a local constant, which as a parameter would not be one, so code that used it at compile time would run at run time, or need it where a constant expression does, such as in a template argument, an argument of a `consteval` function, or a value that braces narrow;
- a variable that would become a parameter has a type that can't be written out, such as a lambda's, a local class, or a variable-length array;
- the selection uses `__func__`, `__PRETTY_FUNCTION__` or `std::source_location::current()`, also in a lambda, a local class, a default argument or a default member initializer, a macro, or a variable inside `decltype` or a `static_assert`;
- the selection has floating-point arithmetic that the compiler may fuse or rearrange with arithmetic in other statements, as `-ffp-contract=fast`, `-ffast-math` and its parts, or their `#pragma`s allow;
- the expression is an element of a vector type, which no reference can bind to;
- the code is C++ before C++11, which has no lambdas, or C++11, and the expression is an lvalue or xvalue, which needs `decltype(auto)`, or it is before C++17 and the expression is a class prvalue, which the lambda may copy or move on return;
- several translation units compile the file, such as a header, and the tool would change it differently as one of them compiles it, such as with another overload, macro, constant or type;
- a translation unit compiles the file as C;
- the selection has inline assembly, which can read the stack pointer, the frame or registers;
- the selection calls `__builtin_constant_p`, `__builtin_object_size` or `__builtin_dynamic_object_size`, which answer what the compiler knows about a local constant where they are called, or is in their argument, where the compiler can prove less about a call;
- the selection is in the initializer of a variable of const type whose value the compiler can work out, which clang uses as a constant even where the language does not make it one, as a `const double` in an array bound, which then declares no variable-length array;
- the selection is in the range of a range-based `for`, which the loop binds to variables it declares there;
- the selection is in a template, a constant expression, or a lambda that captures the variables it uses.

After extracting, it re-parses the workspace and checks that the result compiles, that every name binds as before (with the outer variables now binding to the parameters), and that the call has the expression's type and value category.

## Command

Preview an Extract Non-capturing Lambda / IIFE of the text from line 12, column 19 up to (not including) column 30:

```shell
riktig-cpp extract-iife --experimental --workspace build/compile_commands.json --file src/foo.cpp --from 12:19 --to 12:30
```

See [the command line](command-line.md) for the options every command accepts.
