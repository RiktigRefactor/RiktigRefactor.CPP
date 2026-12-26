# Rename

Rename renames a symbol and every reference to it across every translation unit in `compile_commands.json`, including the headers they include.
It renames a class with its constructors, destructor, specializations and deduction guides, a function template with its explicit specializations, a virtual member with every override in the workspace, and a declaration with its redeclarations in other translation units.

Before renaming, the tool parses every translation unit and records what every name binds to, including in template instantiations.
After renaming, it parses them again and checks that every reference binds to the same declaration as before, that overrides and specializations are unchanged, and that the renamed entity does not become the same entity as an existing one in another translation unit.
It refuses (exit code 1) when, for example:

- a name would be captured by another declaration, or a call would choose another overload, including through argument-dependent lookup in a template instantiation;
- the change would not compile;
- the symbol is declared outside the workspace, overrides a member declared there, is `main`, or has C language linkage;
- a macro mentions the symbol, or the old or new name is a macro, or appears in a skipped `#if` region;
- the old or new name appears where the tool can't tell what it refers to, such as a dependent name in a template that is never instantiated;
- the program gives `dlsym`, `dlvsym` or `GetProcAddress` a string that is the symbol's old or new name for the linker.

## Names in strings

Strings are not renamed.
The linker knows a global variable by its plain name, such as `counter` (Microsoft's by a mangled name, such as `?counter@@3HA`), a function of a C file by its plain name too, and other functions and variables by a mangled name, such as `_ZN5Clock5hoursEv`, which holds the names of the class and namespaces around them and of the types of their parameters.
A string with such a name that the program gives directly to one of the functions above is refused, and so is a constant that the compiler can work out, also as one side of a conditional expression.
Any other string with the old one gives the warning `string-matches-old-name`, since it could reach such a function in a way that the tool does not follow.
A string that only happens to equal the name of something the linker does not know, such as a local variable or a class, or knows by a mangled name, such as a C++ function, gives neither.
Names computed at run time, and functions of other libraries that look up symbols, are a [limitation](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/limitations.md#reflection-and-dynamic-access).

## Command

Rename the symbol at line 12, column 5 to `count`:

```shell
riktig-cpp rename --workspace build/compile_commands.json --file src/foo.cpp --at 12:5 --new-name count --experimental
```

See [the command line](command-line.md) for the options every command accepts.
