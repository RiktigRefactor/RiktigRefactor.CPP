# Extract Non-capturing Lambda / IIFE

Extract Non-capturing Lambda / IIFE wraps a selected expression, or whole statements of one block, in an immediately-invoked lambda:

## Before

```cpp
auto total = price * qty;
```

## After

```cpp
auto total = [](double price, int qty) { return price * qty; }(price, qty);
```

Local variables used in the selection become parameters with the same names.
A variable is passed by value only when it is a scalar that the selection only reads and that the function never aliases (no address taken, no reference bound to it, no lambda capturing it by reference, also in a constructor's member initializers), and, in a `constexpr` function, that is declared with a value; otherwise it is passed by reference, so writes and object identity are kept.
Members are reached through `[this]`.
An lvalue or xvalue expression returns `decltype(auto)`, so assigning to the result or taking its address works as before.
Selected statements are re-indented one level inside the lambda's braces.
A lambda right after `[`, as in a subscript, also with a comment between them, is parenthesized, since `[[` would begin an attribute.

## A selection that returns

Selected statements may contain a `return` of the enclosing function when they are the end of its body and every path through them returns, throws or never ends:

### Before

With the last two statements of the body selected.

```cpp
int classify(int value) {
    int doubled = value * 2;
    if (doubled < 0) {
        return 1;
    }
    return 0;
}
```

### After

```cpp
int classify(int value) {
    int doubled = value * 2;
    return [](int doubled) -> int {
        if (doubled < 0) {
            return 1;
        }
        return 0;
    }(doubled);
}
```

The lambda has the enclosing function's return type, written out.
In a constructor or destructor, which can't return a value, the call is a statement without `return`.
Where the enclosing function returns no value, a path may also run off the end.

It refuses such a selection when:

- it is not directly in the function's body, is not the last thing there, or is in a function-try-block;
- the function returns a value (`main` too), and a path can run off the end, also through a `switch` over every enumerator without a `default`, or because a condition is constant only while a variable is not a parameter;
- it returns or throws by name a variable declared before it that is passed by reference, unless only a scalar's value is read, or the variable is a trivially copyable aggregate of exactly the returned type whose address nothing could have kept: the function moved from the variable, and the lambda would copy it;
- it returns a braced list that uses a constant declared before it, which would become a parameter and could no longer be narrowed;
- the function returns a class, and the language version is older than C++17, or the function has a `return` before the selection and the selection returns a variable whose moves could be observed;
- the address of a variable in the selection, or of a returned object that could be in registers, could be kept, and an object declared before the selection has a destructor that could read it (the containers, strings and `unique_ptr` of the standard library, with harmless elements and the standard allocator and deleter, can't);
- an object in the selection has a destructor that can throw, and the function returns a class with a destructor;
- the return type is deduced, and the selection names the function, or the type can't be written out the same for every target;
- it has a `[[clang::musttail]]` call.

## Refusals

It refuses when it can't prove that wrapping keeps behavior, for example when:

- the selection contains `return` (other than [as above](#a-selection-that-returns)), `break` or `continue` leaving it, `[[fallthrough]]` to a `case` label outside it, `goto`, `asm goto`, a label, or `co_await`;
- the enclosing function does not throw (`noexcept`, `throw()` or `__attribute__((nothrow))`) and the selection has an object with a destructor, which an exception would destroy while leaving the lambda, where before the program ended without destroying it;
- a selected statement declares the name of a variable that the selection uses before it, which would redeclare its parameter;
- the selected statements end a statement expression, whose last statement gives it its value;
- the expression creates a temporary that the lambda would destroy earlier while something could still refer to it (also one that a call in it could keep the address of, unless the expression is a whole full-expression, and a class object whose constructor or member function sees `this`), or constructs, by code that could keep its address, an object of a type that can be returned in registers as a copy, or a selected statement declares a variable whose destructor would run, or that a pointer or reference (also one its constructor keeps) could still refer to when its lifetime ends, before the rest of its block;
- the address of a variable in selected statements that end their block could be kept, and an object declared before them in that block has a destructor that could read it, [as for a selection that returns](#a-selection-that-returns);
- the enclosing function returns a value or is `[[noreturn]]`, and ends in a selection that has no `return`, as with `throw`: a compiler can't see that the call ends the function too, and warns that it could run off its end;
- it throws by name a variable of class type that is declared before it, unless copying it is the same, [as for a selection that returns](#a-selection-that-returns): `throw` moved from the variable, and the lambda would copy it;
- something declared in the selected statements, also an enumerator of an unscoped enumeration, is used after them, or a selected `using` declaration or directive does not end its block;
- the expression is a null pointer constant `0`, a lambda expression, a function name, a member that `&` makes a pointer to member of, a string literal initializing an array, a throw-expression in a conditional expression, or a variable or member whose declared type `decltype(auto)` deduces;
- the expression is a floating-point multiplication that the addition or subtraction around it could fuse with into one multiply-add, also through casts, signs, `__extension__`, `_Generic`, `__builtin_choose_expr`, `__real__`, a braced initializer such as `double{...}`, a comma and a conditional expression, or is in the condition of a conditional expression that gives such a multiplication, which the compiler fuses only when it works out the condition;
- the selection has floating-point arithmetic that the compiler may fuse or rearrange with arithmetic in other statements, as `-ffp-contract=fast`, `-ffast-math` and its parts, or their `#pragma`s allow;
- the expression is an element of a vector type, which no reference can bind to;
- a variable that would become a parameter has a type that can't be written out, such as a lambda's, a local class, or a variable-length array;
- the code is C++ before C++11, which has no lambdas, or C++11, and the expression is an lvalue or xvalue, which needs `decltype(auto)`, or it is before C++17 and the expression is a class prvalue, which the lambda may copy or move on return;
- a translation unit compiles the file as C;
- the selection has inline assembly, which can read the stack pointer, the frame or registers;
- the selection uses `__func__`, `__PRETTY_FUNCTION__` or `std::source_location::current()`, also in a lambda, a local class, a default argument or a default member initializer, a macro, or a variable inside `decltype` or a `static_assert`;
- the selection uses a variable declared before it in what is evaluated at compile time, such as an array bound, a template argument, the initializer of a constant or a constant that braces narrow: the parameter that takes its place is not a constant;
- the selection calls `__builtin_constant_p`, `__builtin_object_size` or `__builtin_dynamic_object_size`, which answer what the compiler knows about a local constant where they are called, or is in their argument, where the compiler can prove less about a call;
- the selection is in the initializer of a variable of const type whose value the compiler can work out, which clang uses as a constant even where the language does not make it one, as a `const double` in an array bound;
- the selection is in the range of a range-based `for`, which the loop binds to variables it declares there;
- the selection is in a template, a constant expression, or a lambda that captures the variables it uses;
- the selection is in a `constexpr` function, or initializes a constant, and the language version is older than C++17, where no lambda is evaluated at compile time;
- the selection could be evaluated at compile time where it is, and a compiler could find that the lambda is not `constexpr`, because every path through it uses what compilers evaluate only as an extension, such as `strlen` or a `const double`, or reaches a call of a function that is not `constexpr` under a condition the compiler knows.

After extracting, it re-parses the workspace and checks that the result compiles, that every name binds as before (with the outer variables now binding to the parameters), that the call has the expression's type and value category, and that no variable of the workspace went from constant to dynamic initialization.

## Command

Preview an Extract Non-capturing Lambda / IIFE of the text from line 12, column 19 up to (not including) column 30:

```shell
riktig-cpp extract-iife --workspace build/compile_commands.json --file src/foo.cpp --from 12:19 --to 12:30 --experimental
```

See [the command line](command-line.md) for the options every command accepts.
