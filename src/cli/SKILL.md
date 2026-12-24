---
name: riktig-cpp
description: Use when renaming, extracting, inlining, or moving C++ code. riktig-cpp makes behavior-preserving refactorings, or refuses.
---

# riktig-cpp

For the refactorings below, prefer this tool over editing by hand.
It checks each change and refuses when it cannot show that the change preserves behavior; a hand edit might not.

Every refactoring is still experimental, so it might change behavior in cases that nobody has found yet, and needs `--experimental`.
Review the diff, then build and run the tests after using one.

## Refactorings

| Command | Location | What it does |
| --- | --- | --- |
| `rename --new-name NAME` | cursor | Renames a symbol and every reference to it in every translation unit of the workspace, including headers. |
| `extract-iife` | range | Wraps an expression or whole statements of one block in an immediately-invoked non-capturing lambda. |
| `extract-method --new-name NAME` | range | Moves an expression or whole statements of one block into a new function, or private member function, and calls it. |
| `make-method-static [--receiver-name NAME]` | cursor on the method | Makes an instance method static, taking its receiver as the first parameter. |
| `move-static-member --target QUALIFIED_NAME` | cursor on the member | Moves a static member, or a namespace-scope function or variable, to another class or namespace and updates every reference. |
| `convert-to-instance-method --receiver PARAMETER` | cursor on the method | Makes a static method an instance method of the class that its parameter `PARAMETER` refers to. |
| `extract-object-from-arguments --parameters A,B --type-name NAME [--parameter-name NAME]` | cursor on the function | Groups adjacent parameters into a new aggregate type and updates the calls. |
| `replace-duplicate-method --keep-at LINE:COLUMN [--keep-file FILE]` | cursor on the duplicate | Redirects every call of the duplicate to the identical function at `--keep-at`, and deletes the duplicate. |
| `extract-variable --new-name NAME` | range on the expression | Assigns a scalar expression to a new `auto` variable just before its statement and uses the variable in its place. |
| `extract-constant --new-name NAME` | range on the literal | Moves a literal to a `constexpr` variable before its function. |
| `inline-variable` | cursor on the variable | Replaces the use of a local that is assigned once with its value. |
| `inline-function` | cursor on the call | Replaces a call of a function that returns one scalar expression with that expression. |
| `remove-dead-assignment` | cursor on the variable | Deletes an assignment to a local that is never read. |
| `remove-unused-include` | cursor on the `#include` line | Deletes an `#include` that nothing needs. |
| `introduce-guard-clause` | cursor on `if` | Un-nests an `if` by leaving early. |
| `replace-parameter-with-value` | cursor on the parameter | Drops a parameter that every call passes the same literal, and declares it as the first local of the body. |
| `return-from-each-branch` | cursor on the returned variable | Returns the value from each branch instead of assigning a variable that is then returned. |
| `unroll-loop` | cursor on `for` | Replaces a small loop with a copy of its body per iteration. |

## Locations

```shell
riktig-cpp rename --workspace build/compile_commands.json --file src/order.cpp --at 12:5 --new-name total --experimental
riktig-cpp extract-iife --workspace build/compile_commands.json --file src/order.cpp --from 12:19 --to 12:30 --experimental
```

`--workspace` is a `compile_commands.json` file, or the directory holding it.
Without one the tool refuses to guess how to resolve includes and macros; CMake writes it with `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON`.
A cursor command takes `--at LINE:COLUMN`; a range command takes `--from LINE:COLUMN --to LINE:COLUMN`.
Lines and columns are 1-based; columns count Unicode scalar values.
`--to` is the position just after the selection.
Line and column numbers are easy to get wrong, and a wrong location can still succeed, preserving behavior while changing the wrong code.
Check the diff changes the code you meant before passing `--apply`.

## Results

By default the command prints a diff and writes nothing; `--apply` writes the files, and `--json` prints the result as JSON.
The exit code is 0 on success, 1 on a refusal, and 2 on an error such as an unknown file.

A successful result can have warnings: `visible-outside-workspace` says that code outside the workspace could be using what changed, and is not updated.
A refusal has a code, a message, usually a location, and sometimes a suggestion.
Change the selection or the code as it says, then retry.
Do not make the same change by hand to get around a refusal without telling the user that it is not verified.

## Commits

Commit refactorings separately from behavior changes.
