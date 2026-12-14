# Command line

```shell
riktig-cpp <refactoring> --experimental --workspace build/compile_commands.json --file src/foo.cpp --at 12:5 [refactoring options]
```

Positions are 1-based, and columns count Unicode scalar values.
`--workspace` accepts `compile_commands.json` or the directory holding it; the tool needs it to resolve includes and macros, and refuses to guess without it.
CMake writes it with `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON`.

- `--apply` writes the changes to disk.
- `--json` prints the result using the shared protocol, without the diff.

The exit code is 0 on success, 1 when the refactoring is refused, and 2 on an error such as an unknown file.
Each refusal has a code, listed in [refusal codes](../refusal-codes.md).

## Experimental refactorings

Every refactoring is experimental: none yet meets the specification's [Experimental refactorings](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/principles.md#experimental-refactorings), so each might change behavior in cases that nobody has found yet.
`--experimental` runs one; without the option, the command refuses with the code `experimental-refactoring`.
The option may come anywhere on the command line, also before the refactoring.
`riktig-cpp doctor` marks each experimental refactoring.

`riktig-cpp install` prints instructions for an AI agent to install a `riktig-cpp` skill that runs `riktig-cpp skill`.

There are no release binaries yet; build from a clone and run `build/riktig-cpp`.

## Reporting an issue

`riktig-cpp report-issue` prints a draft issue body to stdout and exits 0; it needs no workspace and sends nothing.
When the tool crashes, its error output ends with a line pointing to this command.

## Doctor

`riktig-cpp doctor [--workspace build/compile_commands.json] [--json]` reports whether the tool can refactor in a workspace: the tool, OS and runtime, whether npm has a newer version, whether `compile_commands.json` loads, the refactorings, each marked when it is experimental, git, and, under Claude Code (`CLAUDECODE=1`), whether the skill can be found.
It changes nothing, and exits 2 only when the workspace does not load.
The newer-version check needs `curl`, and is skipped when `CI`, `NO_UPDATE_NOTIFIER` or `RIKTIG_NO_UPDATE_CHECK` is set, or for a build from source.

## Refactorings

- [Rename](rename.md): `rename`
- [Extract Non-capturing Lambda / IIFE](extract-iife.md): `extract-iife`
- [Extract Method](extract-method.md): `extract-method` (`--from`, `--to`, `--new-name`)
- [Make method static](make-method-static.md): `make-method-static`
- [Move static member](move-static-member.md): `move-static-member`
- [Convert static method to instance method](convert-static-method-to-instance-method.md): `convert-to-instance-method`
- [Extract object from arguments](extract-object-from-arguments.md): `extract-object-from-arguments`
- [Extract constant](extract-constant.md): `extract-constant` (`--from`, `--to`, `--name`)
- [Extract variable](extract-variable.md): `extract-variable` (`--from`, `--to`, `--new-name`)
- [Inline function](inline-function.md): `inline-function`
- [Replace duplicate method](replace-duplicate-method.md): `replace-duplicate-method` (`--at` the function to keep, `--duplicate-at` and optionally `--duplicate-file`)
- [Replace parameter with value](replace-parameter-with-value.md): `replace-parameter-with-value`
- [Return from each branch](return-from-each-branch.md): `return-from-each-branch`
- [Unroll loop](unroll-loop.md): `unroll-loop`
- [Remove dead assignment](remove-dead-assignment.md): `remove-dead-assignment`
- [Inline variable](inline-variable.md): `inline-variable`
- [Remove unused import (C++: `#include`)](remove-unused-include.md): `remove-unused-include`
- [Introduce guard clause](introduce-guard-clause.md): `introduce-guard-clause`
