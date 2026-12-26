# Replace Parameter with Value

Replace Parameter with Value removes a parameter that every caller sets to the same literal, and declares it as the first local variable of the function instead:

## Before

```cpp
double discounted(double price, double rate) {
    return price * (1 - rate);
}
double total() { return discounted(100, 0.5) + discounted(30, 0.5); }
```

## After

```cpp
double discounted(double price) {
    double rate = 0.5;
    return price * (1 - rate);
}
double total() { return discounted(100) + discounted(30); }
```

The parameter is removed from every declaration of the function (a header may name it differently), and the argument is removed from every call.
Only scalar parameters taken by value (numbers, characters, booleans, enumerations and pointers) are supported, and the arguments must be literals that are written identically and have the same type.
The new variable is an ordinary local, so the body may still assign to it or capture it in a lambda.

It refuses when it can't prove that the change keeps behavior, for example when:

- the function has a role by convention, such as `begin` or `swap`, its body has code that conditional compilation skips, or it reads its own signature, as with `__PRETTY_FUNCTION__` or `std::source_location`;
- the cursor is not on a function parameter;
- the parameter is a reference, a class type or a member pointer, or has a default argument;
- the function is virtual or overrides one, is a template or a member of a template, is `main`, has C linkage, or is a constructor, destructor, conversion or operator;
- the function is used other than by calling it (its address is taken), or nothing calls it;
- a call passes something other than a literal, or the calls pass different literals;
- the parameter's name is used in the function's declaration outside the parameter (a trailing return type or `noexcept` specification);
- removing the parameter would give the function the signature of another overload, or make a call bind to a different overload;
- a declaration or call is written with a macro, or a preprocessor line sits next to the removed parameter or argument;
- code outside the workspace refers to the function, which this tool cannot see: callers outside the workspace are a known limitation.

After the change, it re-parses the workspace and checks that the result compiles and that every name binds as before.

## Command

Preview a Replace Parameter with Value for the parameter whose name is at line 12, column 30 (or a use of it in the body):

```shell
riktig-cpp replace-parameter-with-value --workspace build/compile_commands.json --file src/foo.cpp --at 12:30 --experimental
```

See [the command line](command-line.md) for the options every command accepts.
