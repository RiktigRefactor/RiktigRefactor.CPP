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
- `--commit` implies `--apply`, then commits with that message; see [committing](#committing).
- `replace-duplicate-method` takes `--keep-at`, `--keep-file` and `--keep-selection-pattern` for the function to keep.
- `--allow-caller-info-changes` is accepted by every refactoring but Rename, so that one command works in every language; this tool still refuses a change of caller information.
- An option that the command does not take is a usage error.

The exit code is 0 on success, 1 when the refactoring is refused, and 2 on a mistake in the request, such as an unknown file or option.
It is 3 only when `--commit` applied the change but git made no commit.
Warnings about a successful result go to stderr, or are in the JSON result.
Each refusal and warning has a code, listed in [refusal codes](../refusal-codes.md); `riktig-cpp explain-refusal CODE` prints what it means and what to do, and `--json` gives that as JSON.

`riktig-cpp install` prints instructions for an AI agent to install a `riktig-cpp` skill that runs `riktig-cpp skill`.

There are no release binaries yet; build from a clone and run `build/riktig-cpp`.

## Committing

`--commit` stages and commits only the files that the refactoring edited, as the [specification](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/commit-message-generation.md#committing) says.
Other changes stay as they were, staged or not.
It never amends, never pushes, and never skips hooks.

Before it writes anything, it refuses:

- with `not-a-git-repository`, when neither the workspace nor the file to edit is in a git work tree, or git can't be run;
- with `uncommitted-changes`, when a file that it would edit has staged or unstaged changes, is not tracked (also in a submodule of the workspace's repository), or git is told to overlook its changes (`assume-unchanged`, `skip-worktree`);
- with `uncommitted-changes`, when another file that the check may have relied on is changed, untracked or deleted.
  Those are the files that a translation unit reads, whatever their names, and every source or build file of the repository, such as `.cpp`, `.h` and `.proto` files, `CMakeLists.txt`, `.cmake` files and makefiles.
  Files that git ignores don't count, and neither do an untracked `compile_commands.json` and untracked files in a build directory of CMake or Meson;
- with `uncommitted-changes`, when a merge, cherry-pick or revert is in progress, or files have merge conflicts.

It commits on a detached HEAD, and in a rebase that stopped with nothing left to commit, as git does.
A workspace in a submodule or a linked worktree is committed there.

When git does not make the commit, for example because a hook rejects it or git has no user name, the change stays applied and staged.
The result is a success with the warning `commit-failed`, which holds git's output, and the exit code is 3.
Hooks run as usual, so what a hook itself stages is in the commit too.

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
  Change Comment and Remove Comment don't report it for the comment that they are about.
- `tool-may-read-comment`: the old or the new comment of Change Comment or Remove Comment looks like one that a [linter, formatter or other tool](change-comment.md#comments-that-other-tools-read) reads.

## Reporting an issue

`riktig-cpp report-issue` prints a draft issue body to stdout and exits 0; it needs no workspace and sends nothing.
When the tool crashes, its error output ends with a line pointing to this command.

## Doctor

`riktig-cpp doctor [--workspace build/compile_commands.json] [--json]` reports whether the tool can refactor in a workspace: the tool, OS and runtime, whether npm has a newer version, whether `compile_commands.json` loads, the refactorings, git, and, under Claude Code (`CLAUDECODE=1`), whether the skill can be found.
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
- [Change Comment](change-comment.md): `change-comment` (`--range`, `--new-text`, or `--new-text -` for stdin)
- [Remove Comment](change-comment.md): `remove-comment` (`--range`)
