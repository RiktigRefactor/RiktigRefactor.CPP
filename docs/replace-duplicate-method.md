# Replace Duplicate Method with Call

Replace Duplicate Method with Call takes two functions that do the same thing, redirects every call of the duplicate to the function to keep, and deletes the duplicate:

## Before

```cpp
int area(int width, int height) { return width * height; }
int surface(int w, int h) { return w * h; }
int roomSize() { return surface(3, 4); }
```

## After

```cpp
int area(int width, int height) { return width * height; }
int roomSize() { return area(3, 4); }
```

In C++ the methods are free functions in the same namespace.
You place the cursor on the duplicate, on its declaration or one of its calls, and give the position of the function to keep in the same way.
Every declaration of the duplicate is deleted, including prototypes in headers.

Two functions are equivalent when they are identical after binding: the same function type (return type, parameter types and `noexcept`), the same syntax tree in the body, parameter and local names matched consistently, and every other name bound to the same declaration.
The functions' own names may differ, so two recursive functions that each call themselves are equivalent.

It refuses when it can't prove that the redirect keeps behaviour, for example when:

- the function has a role by convention, such as `begin` or `swap`, its body has code that conditional compilation skips, or it reads its own signature, as with `__PRETTY_FUNCTION__` or `std::source_location`;
- the two functions are the same function, are not both free functions in the same namespace, or are templates, `main`, variadic or `extern "C"`;
- either function is an instance method or a static member function;
- either function has default arguments;
- the function types differ, or the bodies are not equivalent (a name that looks the same but binds to a different declaration, different literals or operators, or constructs the comparison does not know, such as lambdas, range-based `for` and `switch`);
- a body uses a function-local `static`, `__func__` or a lambda;
- the duplicate is used other than by calling it, for example by taking its address;
- a call of the duplicate is in a macro or a template, or code outside the workspace uses it;
- the name of the function to keep would bind to something else at a call site, or would not yet be declared there.

It warns when [code outside the workspace](command-line.md#warnings) could be using the duplicate.

After redirecting, it re-parses the workspace and checks that the result compiles and that every name binds as intended.

## Command

Preview a replacement of the duplicate whose name is at line 20, column 5 of `src/shapes.cpp` with the function whose name is at line 12, column 5 of `src/shapes.cpp`:

```shell
riktig-cpp replace-duplicate-method --workspace build/compile_commands.json --file src/shapes.cpp --at 20:5 --keep-at 12:5 --experimental
```

When the function to keep is in another file, add `--keep-file src/other.cpp`.

See [the command line](command-line.md) for the options every command accepts.
