# Command line

```shell
riktig-cpp <refactoring> --workspace build/compile_commands.json --file src/foo.cpp --at 12:5 [refactoring options] --experimental
```

Positions are 1-based, and columns count Unicode scalar values.
A refactoring of a cursor takes `--at LINE:COLUMN`, and one of a range takes `--range LINE:COLUMN-LINE:COLUMN`, which ends just after the selection.
`--selection-pattern REGEX` [checks the location](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/request-and-result-protocol.md#checking-the-location), or with one capturing group and no position, gives it; see [selection patterns](#selection-patterns).
`--workspace` accepts `compile_commands.json` or the directory holding it; the tool needs it to resolve includes and macros, and refuses to guess without it.
CMake writes it with `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON`.

- `--experimental` is needed for every refactoring: all of them are [experimental](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/correctness-and-refusal-principles.md#experimental-refactorings) in this tool, and without it the command refuses with `experimental-refactoring`.
- `--apply` writes the changes to disk.
  It writes nothing when a file can't be written, has changed since the tool read it, or is reached through a symbolic link that leads out of the workspace.
- `--json` prints the result using the shared protocol, without the diff.
- `--commit-message` prints a generated [commit message](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/commit-message-generation.md) after the diff; with `--json`, it adds `commit` to the result, which is otherwise left out.
- `replace-duplicate-method` takes `--keep-at`, `--keep-file` and `--keep-selection-pattern` for the function to keep.
- `--allow-caller-info-changes` is accepted by every refactoring but Rename, so that one command works in every language; this tool still refuses a change of caller information.
- An option that the command does not take is a usage error.

The exit code is 0 on success, 1 when the refactoring is refused, and 2 on a mistake in the request, such as an unknown file or option.
Warnings about a successful result go to stderr, or are in the JSON result.
Each refusal and warning has a code, listed in [refusal codes](../refusal-codes.md); `riktig-cpp explain-refusal CODE` prints what it means and what to do, and `--json` gives that as JSON.

`riktig-cpp install` prints instructions for an AI agent to install a `riktig-cpp` skill that runs `riktig-cpp skill`.

There are no release binaries yet; build from a clone and run `build/riktig-cpp`.

## Selection patterns

The pattern sees the file without its byte order mark, and with every line break as `\n`.
`.` also matches line breaks, `^` and `$` match at the start and end of each line, and `\A` and `\z` at those of the file.
The rest is as in ECMAScript: literals and escapes, classes such as `[a-z_]` and `\w`, `\b`, `|`, `(?:…)`, one capturing group, and greedy and lazy repetition.
There are no lookarounds, backreferences or named groups.

## MCP

See [the MCP server](mcp.md).

## Warnings

- `visible-outside-workspace`: a declaration that is renamed, removed, moved, or given another signature is in a header, has external linkage and is not private, so code outside the workspace could be using it.
  The tool does not update such code; it never refuses for this reason.
- `comment-lost`: a comment in code that the refactoring deletes or replaces is dropped.

## Reporting an issue

`riktig-cpp report-issue` prints a draft issue body to stdout and exits 0; it needs no workspace and sends nothing.
When the tool crashes, its error output ends with a line pointing to this command.

## Doctor

`riktig-cpp doctor [--workspace build/compile_commands.json] [--json]` reports whether the tool can refactor in a workspace: the tool, OS and runtime, whether npm has a newer version (`riktig-cpp` is not on npm yet, which it says), whether `compile_commands.json` loads, the refactorings, git, and, under Claude Code (`CLAUDECODE=1`), whether the skill can be found.
It changes nothing, and exits 2 only when the workspace does not load.
The newer-version check needs `curl`, and is skipped when `CI`, `NO_UPDATE_NOTIFIER` or `RIKTIG_NO_UPDATE_CHECK` is set, or for a build from source.

## Refactorings

- [Rename](rename.md): `rename`
- [Extract Non-capturing Lambda / IIFE](extract-iife.md): `extract-iife`
- [Extract Method](extract-method.md): `extract-method` (`--range`, `--new-name`)
- [Make Method Static](make-method-static.md): `make-method-static`
- [Move Static Member](move-static-member.md): `move-static-member`
- [Convert Static Method to Instance Method](convert-static-method-to-instance-method.md): `convert-to-instance-method`
- [Extract Object from Arguments](extract-object-from-arguments.md): `extract-object-from-arguments`
- [Extract Constant](extract-constant.md): `extract-constant` (`--range`, `--new-name`)
- [Extract Variable](extract-variable.md): `extract-variable` (`--range`, `--new-name`)
- [Inline Function](inline-function.md): `inline-function`
- [Replace Duplicate Method](replace-duplicate-method.md): `replace-duplicate-method` (`--at` the duplicate, `--keep-at` and optionally `--keep-file` the function to keep)
- [Replace Parameter with Value](replace-parameter-with-value.md): `replace-parameter-with-value`
- [Return from Each Branch](return-from-each-branch.md): `return-from-each-branch`
- [Unroll Loop](unroll-loop.md): `unroll-loop`
- [Remove Dead Assignment](remove-dead-assignment.md): `remove-dead-assignment`
- [Inline Variable](inline-variable.md): `inline-variable`
- [Remove Unused Import (C++: `#include`)](remove-unused-include.md): `remove-unused-include`
- [Introduce Guard Clause](introduce-guard-clause.md): `introduce-guard-clause`
