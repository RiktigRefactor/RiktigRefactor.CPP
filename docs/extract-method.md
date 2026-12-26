# Extract Method

Extract Method moves a selected expression, or whole statements of one block, into a new function and calls it in their place:

## Before

```cpp
double invoice(double subtotal, double rate) {
    double tax = subtotal * rate;
    return subtotal + tax;
}
```

## After

```cpp
static double computeTax(double subtotal, double rate) {
    return subtotal * rate;
}

double invoice(double subtotal, double rate) {
    double tax = computeTax(subtotal, rate);
    return subtotal + tax;
}
```

It is [Extract Non-capturing Lambda / IIFE](extract-iife.md) with a name and a new home, and it shares that refactoring's analysis of the selection.
Local variables used in the selection become parameters with the same names, by value only for scalars that the selection only reads, that have a value from their declaration and that nothing aliases, also through the result of assigning or incrementing them, and by reference otherwise.
A private or protected member alias in the type of a parameter or of the result is written as the type it stands for, which a free function can name.
An lvalue or xvalue expression returns `decltype(auto)`; another expression returns its type, written out, or `auto` for the type of `sizeof` or of a pointer difference, which the compiler names with a name no program can spell, and for `long`, `long long` and their unsigned types with no alias, as arithmetic on `std::size_t` or `std::int64_t` can give on this target, and which another target makes narrower or a different type.
A member alias of a class template that depends on the template arguments, such as `std::vector<int>::size_type` in some standard libraries, is written as a member of the specialization, without its default template arguments, since each standard library spells the type it stands for differently; one that does not depend on them is written as the type it stands for.

Selected statements at the end of the enclosing function may `return` from it, [as in Extract Non-capturing Lambda / IIFE](extract-iife.md#a-selection-that-returns): the new function has the enclosing function's return type, and the call is returned, except in a constructor or destructor.

## Where the new function goes

- A selection that uses no `this` and no non-public member becomes a `static` function, directly before the enclosing function, in a source file.
- A selection in a member function that is defined in its class becomes a private member function defined directly before it.
  The tool writes `private:` before the new function and the access that was in effect after it, unless the enclosing function is the first member of a private section.
- A selection in a member function that is defined outside its class becomes a private member function that is declared at the end of the class and defined directly before the enclosing definition.
  The declaration gets a `private:` label unless the class already ends in a private section.
  The new function is `inline` when the enclosing one is.

A member function is `static` when the selection does not use `this`, and otherwise has the `const` and `volatile` qualifiers of the enclosing function.
The new function is `constexpr` or `consteval` when the enclosing function, or the lambda the selection is in, is, also without the keyword.
So `int s = f(1);` at namespace scope is still initialized at compile time when only another path through `f` calls a function that is not `constexpr`.
The keyword is left out when every path through the selection reaches something that is never evaluated at compile time, such as a `throw` or a call of a function that is not `constexpr`: compilers reject a `constexpr` function like that, and the enclosing function is a constant only when it does not reach the selection.
It is never `noexcept`, so an exception leaves it as it left the selection.
Comments directly before the enclosing function stay with it.
A call right after a keyword or a name, as in `return(a + b)`, is written after a space.

## Refusals

It refuses whatever Extract Non-capturing Lambda / IIFE refuses, and also when:

- the name is not an identifier, is a keyword or a macro, or has a role by convention, such as `main`, `begin`, `swap` or `serialize`;
- a keyword that the tool writes, such as `private`, `static` or `return`, is the name of a macro;
- the name is already written in a file of the workspace that the edited files' translation units read, so that it could come to mean the new function, or the new function could hide or overload what it means; for a `static` function, when the name appears anywhere in the translation unit, including the headers of libraries; for a member, when a macro makes the name, by pasting tokens or in a definition outside the workspace;
- a base class has a member with the name;
- the selection is not in a function body: a member initializer, a default argument, a default member initializer;
- the enclosing function is a template or a member of a class template, is defined by a macro, is a friend defined in a class, is in a linkage specification such as `extern "C"`, is a member of a local class, or has an attribute the tool does not know to leave the body alone;
- the new function would be a `static` function in a header, where every translation unit would get its own copy;
- the selection uses something declared in the enclosing function that is not a variable passed as a parameter: a static local, a local type or enumerator, a local `using`, or a function declared after the place of the new function;
- the selection uses a block-scope declaration of a function or variable, such as `void g(double);`, which hides other declarations of its name in the enclosing function;
- a parameter or the result of a new member defined in the class has a member type that the class declares after the enclosing function, which only the bodies of its members see there;
- the selection uses a member that the enclosing function may only use as a friend;
- a `#pragma` or another directive is written directly before the enclosing function, between its start and the selection (there also a `_Pragma` operator, or a macro that expands to one), in the body of the class that gets the declaration, or in the class body before an enclosing function defined there;
- the selection initializes a constant, or is, or is an operand of, a constant that braces narrow, and the new function is not `constexpr`;
- the selection could be evaluated at compile time where it is, and the tool can't tell that every compiler accepts the new function as `constexpr`: every path through it uses what compilers evaluate only as an extension, such as `strlen` or a `const double`, or reaches a call of a function that is not `constexpr` under a condition the compiler knows, or, in a `constexpr` function, only assigns to a global variable; or the language is C++11 and the new function has no result;
- the selection is in a lambda that captures `*this` by copy;
- the selection uses the enclosing function, and its return type is deduced;
- the new function's return type would be `auto` or `decltype(auto)`, and the code is C++11 or earlier.

After extracting, it re-parses the workspace and checks that the result compiles, that every name binds as before (with the outer variables now binding to the parameters), that the call reaches the new function and has the selection's type and value category, that the new function has internal linkage or is a private, non-virtual member that overrides nothing, and that no other name binds to it, that a `constexpr` new function can be a constant, and that no variable of the workspace went from constant to dynamic initialization.

[Hazards](hazards.md) lists how it answers each hazard of the specification.

## Command

Preview an Extract Method of the text from line 12, column 19 up to (not including) column 30:

```shell
riktig-cpp extract-method --workspace build/compile_commands.json --file src/foo.cpp --from 12:19 --to 12:30 --new-name computeTax --experimental
```

See [the command line](command-line.md) for the options every command accepts.
