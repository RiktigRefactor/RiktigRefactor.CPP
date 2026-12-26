# To do

## Remaining work

- Publish to npm for the first time (see [publishing to npm](CONTRIBUTING.md#publishing-to-npm)); then add the npm badge to the README, and take out what says it is not on npm yet.
- The release archives and npm packages link LLVM and clang statically, but don't carry LLVM's license: add it.
- A compile database that names `g++`, `c++`, a link elsewhere, or a missing compiler can be read with another GCC's headers (GCC 12 instead of 14 in the `gcc:14` image): resolve the compiler, and refuse if it is not found.
- Rename refuses `preprocessor-region` when the name also appears in a region that conditional compilation skips (`absl::Duration` in abseil-cpp), so the 100k performance project renames `absl::TimeZone`.
  A rename in abseil-cpp (161 translation units) was killed for lack of memory on a 7 GB machine, so the benchmark needs the 16 GB CI runner for it; reduce the tool's memory use to run it locally.
- Make the tool standalone (see [principles](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/correctness-and-refusal-principles.md#standalone)): check on a clean machine that the release archives (static LLVM and clang) run with nothing installed.
- Refuse cleanly when the repo uses a language version the bundled analyzer cannot parse, and when the repo's build tool is missing but needed.
- Proceed with `allowCallerInfoChanges`, with a warning at each affected call: every refactoring but Rename accepts the option, and still refuses `__PRETTY_FUNCTION__` and `std::source_location`.
- Extract Constant and Extract Variable: take `additionalOccurrences` (`--also`).
- Move Static Member can't name a target in an unnamed namespace, and refuses it as `invalid-target`.
- Rename knows the symbols of the C library from clang's builtins and a list in `NameChecks.cpp`; a global variable that takes the name of a symbol in another library that no header in the program declares is not refused.
- Answer the hazard catalogue in `docs/hazards.md` for the refactorings other than Extract Method.
- Run the every-place tests (`RIKTIG_EVERY_PLACE=1`) after the changes to Extract Method and Extract Non-capturing Lambda / IIFE.
- MCP: a call that never ends blocks the server, as with code on which clang itself never finishes.
  A thread can't be stopped safely from outside, so a time limit needs each call to run in a process of its own.
- A file without an include guard that one translation unit compiles more than once is refused (`contexts-differ`), also where the code means the same each time.
  Rename accepts it.
- Refuse a precompiled header with a true reason, or read it, when `-include-pch` has no `-include` of its header beside it: today it is `input-has-errors`.
- Rename gives no warning for a string with the new name that does not go directly to `dlsym`, such as `const char *name = "renamed"`, although the lookup would then find something.
- Rename takes no `allowDynamicAccess`, which would turn `dynamic-access-possible` into a warning.
- The refactorings that change a signature, or move or delete a function, change or take away its mangled name, and do not check whether a string given to `dlsym` or `GetProcAddress` holds it, as Rename does.
- Rename refuses a name with C linkage (`not-renameable`) because code outside the workspace may use it, but the spec has a refactoring warn for that reason and never refuse.
  Accepting it needs a definition in the workspace, the checks that a global variable gets for its plain name, and a look at assembler files, linker scripts and `.def` files.
- Make Method Static in a header refuses `binding-would-change` when some translation units see a forward declaration of the class first (`struct Mark;` in yaml-cpp), as the inserted class name then binds to a declaration at another place.
- A selection in a header that 35 translation units read (yaml-cpp) takes about a quarter longer and a third more memory, because it is analyzed in each: reuse what two contexts have in common.
- `__builtin_constant_p` of a const variable can change with GCC at `-O0`: GCC works out `x * 0`, `x - x` or `x ? 4 : 4` of a variable, and clang, whose evaluator the tool asks, does not.
  Seen with Inline Function, Extract Method and Extract Non-capturing Lambda / IIFE.
