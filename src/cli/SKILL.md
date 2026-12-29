---
name: riktig-cpp
description: Use when renaming, extracting, inlining, or moving C++ code. riktig-cpp makes behavior-preserving refactorings, or refuses.
---

# riktig-cpp

For the refactorings below, prefer this tool over editing by hand.
It checks each change and refuses when it cannot show that the change preserves behavior; a hand edit might not.

Every refactoring is still experimental, so it might change behavior in cases that nobody has found yet, and needs `--experimental`.
Review the diff, then build and run the tests after using one.

Where `riktig-cpp` is not installed but npm is, run it as `npx -y riktig-cpp`.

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
| `change-comment --new-text TEXT` | range on one whole comment | Replaces a comment with `TEXT`, which has its delimiters; `--new-text -` reads it from stdin. |
| `remove-comment` | range on one whole comment | Deletes a comment and the lines or whitespace that it leaves behind. |

One whole comment is a block comment, or all `//` comments on consecutive lines in one column, where only the first may have code before it.
The tool proves that a changed comment leaves the program the same, not that its text is true.

## When to use which

Refactor for a reason: to make the next change easy, to make code testable, or to understand it.
Refactor first, then change behavior, in separate commits, in small steps.
When the user asked only for a fix or a feature, make only the refactorings that it needs, and say which.

| You want to | Use |
| --- | --- |
| Say what something is | `rename`, `extract-variable`, `extract-constant` |
| Shorten a long function | `extract-method`, after `extract-iife` where it is refused |
| Test one part of a function | `extract-method`, then `make-method-static` if it needs no object |
| Put behavior where its data is | `make-method-static`, `move-static-member`, `convert-to-instance-method` |
| Remove duplication | `replace-duplicate-method`, `extract-constant` |
| Simplify a signature | `extract-object-from-arguments`, `replace-parameter-with-value` |
| Untangle conditions | `introduce-guard-clause`, `return-from-each-branch` |
| Specialize code for one case, then simplify it | `inline-function`, `unroll-loop` |
| Remove a needless layer | `inline-function`, `inline-variable` |
| Delete what is left over | `remove-dead-assignment`, `remove-unused-include` |
| Correct or drop a comment | `change-comment`, `remove-comment` |

See [when and why to refactor](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/refactorings/when-and-why.md).

## Locations

```shell
riktig-cpp rename --workspace build/compile_commands.json --file src/order.cpp --selection-pattern 'double (totl)\(' --new-name total --experimental
riktig-cpp extract-iife --workspace build/compile_commands.json --file src/order.cpp --range 12:19-12:30 --selection-pattern 'price \* qty' --experimental
```

`--workspace` is a `compile_commands.json` file, or the directory holding it.
Without one the tool refuses to guess how to resolve includes and macros; CMake writes it with `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON`.
A cursor command takes `--at LINE:COLUMN`; a range command takes `--range LINE:COLUMN-LINE:COLUMN`, which ends just after the selection.
Lines and columns are 1-based; columns count Unicode scalar values.

Always pass `--selection-pattern`.

> It is important to specify accurately the thing to be refactored: serious mistakes have been made by getting this wrong.
> A wrong location can still succeed, preserving behavior while changing the wrong code.
> Line and column numbers are easy to get wrong.
> In `selectionPattern`, give a regex for the code you intend to change: the whole identifier or keyword for a cursor, or the whole selection for a range.
> Write it from what you mean to change, not by reading back what is at your line and column, or it checks nothing.
> To say which occurrence you mean, include the surrounding code and put a group around the target, as in `var (count) = 0;`.
> Prefer to leave out the line and column: with a group around the target, the tool finds it, and refuses unless the regex matches exactly one place in the file.
> If you do give the line and column, they point at the target, not at the surrounding code.
> Use only one capturing group; write any others as `(?:…)`.
> Escape regex characters such as `(`, `.` and `[`.
> If the call is refused for a mismatch, correct the line and column or leave them out; do not loosen the regex to something like `.*`.

`.` also matches line breaks, `^` and `$` match at each line, `\A` and `\z` at the ends of the file, and there are no lookarounds, backreferences or named groups.
A cursor just after a name is not in it.
`replace-duplicate-method` takes `--keep-selection-pattern` for the function to keep, in the same way.

## Results

By default the command prints a diff and writes nothing; `--apply` writes the files, and `--json` prints the result as JSON.
`--commit-message` prints a suggested commit message too.
`--commit` applies the change and commits only the edited files with that message.
The exit code is 0 on success, 1 on a refusal, 2 on a mistake in the request, such as an unknown file or option, and 3 when `--commit` applied the change but git made no commit.

Read the warnings and tell the user: `visible-outside-workspace` says that code outside the workspace could be using what changed, and is not updated.
`tool-may-read-comment` says that a linter, formatter or other tool may read the old or the new comment; run that tool.
`string-matches-old-name` says that a string, which Rename leaves alone, is the old name by which the linker knows the symbol: check whether the program finds the symbol with it.
A refusal has a code, a message, usually a location, and sometimes a suggestion.
Change the selection or the code as it says, then retry; `riktig-cpp explain-refusal CODE` says more.
Do not make the same change by hand to get around a refusal without telling the user that it is not verified.

## MCP

`riktig-cpp mcp` is a Model Context Protocol server with the same refactorings as tools, named with `_` for `-`.

## Reporting a problem

Report output that changes behavior or does not compile, a crash, or a refusal that looks wrong or whose next step did not help.
Cut the case down to a small standalone program without the user's own code, fill in the draft that `riktig-cpp report-issue` prints, show the user exactly what would be sent, and file it only with their explicit consent each time.

## Commits

Commit refactorings separately from behavior changes, with the whole message, trailers included.
On the command line, `--commit` does that: it applies, then commits only the edited files.
It refuses with `uncommitted-changes`, and writes nothing, while a file that it would edit, or another file that the workspace is built from, has changes that are not committed.
When git makes no commit, the change stays applied and staged, with the warning `commit-failed` and exit code 3.
`--commit-message` prints the message without committing.
An MCP result has it as `commit`: its `subject`, `body` and `trailer`.
It starts with `. r` for a change that is proven to preserve behavior, and with `! r` when a warning says that something may break.
`change-comment` and `remove-comment` have `c` instead of `r`.
