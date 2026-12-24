# Building and testing

The tool is pinned to the clang version in `.mise.toml`.
Install [mise](https://mise.jdx.dev/); it provides clang/LLVM, cmake and ninja:

```shell
./build-and-test
```

`build-and-test` builds and runs every test case; `build-and-test.cmd` does the same on Windows through Git for Windows' Bash, but the build is only tested on Linux.
Run `./tidy-code` to format the code.
See [UPDATING_DEPENDENCIES.md](../UPDATING_DEPENDENCIES.md) for moving to a newer clang.

Test cases live in `tests/cases`, in the [format defined by the specification](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/test-case-format.md).
Every input and expected program is compiled and run, and edge cases must fail under a deliberately naive implementation.

The every-place tests try Extract Method and Extract Non-capturing Lambda / IIFE at every expression and every run of up to three statements in the programs of their cases, where features meet that no single case combines, and check that every program the refactoring accepts to change still passes its own assertion.
They take hours, so they run only when `RIKTIG_EVERY_PLACE=1` is set, and are reported as skipped otherwise:

```shell
RIKTIG_EVERY_PLACE=1 ctest --test-dir build -R every-place --output-on-failure
```

To try the places of some cases only, run the program with a part of their path, such as `build/tests/riktig-cpp-every-place tests/cases/extract-method selection/`.
It also lists the places that the tool refused only because its own final check failed, which are bugs too.

### Citing the C++ standard

Every test case lists the sections of the C++ standard it covers in the `spec` field of its `case.json`, by stable name, written as `C++ [<name>]`, for example `C++ [over.match]`.
Stable names follow the C++20 standard (ISO/IEC 14882:2020) as listed at [eel.is/c++draft](https://eel.is/c++draft/).

## Publishing

`./release` starts the publishing workflow on GitHub, which publishes what `main` on `origin` holds, not your local commits:

```shell
./release 1.2.3       # a release
./release prerelease  # a prerelease, such as v0.1.0-main.9
```

It needs a GitHub login: run `mise -E release exec -- gh auth login` once.

## Limitations

See [limitations](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/limitations.md) for what is out of scope, such as updating comments and strings.
Names captured as strings change with the rename, by design: `__func__`, `typeid(T).name()`, and `std::source_location::function_name()` report the new name.
