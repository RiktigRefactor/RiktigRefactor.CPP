# To do

## Remaining work

- Rename refuses `preprocessor-region` when the name also appears in a region that conditional compilation skips (`absl::Duration` in abseil-cpp), so the 100k performance project renames `absl::TimeZone`.
  A rename in abseil-cpp (161 translation units) was killed for lack of memory on a 7 GB machine, so the benchmark needs the 16 GB CI runner for it; reduce the tool's memory use to run it locally.
- Make the tool standalone (see [principles](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/correctness-and-refusal-principles.md#standalone)): check on a clean machine that the release archives (static LLVM and clang) run with nothing installed.
- Refuse cleanly when the repo uses a language version the bundled analyzer cannot parse, and when the repo's build tool is missing but needed.
- Add a case for the `copy-elision` refusal before C++17, with `"languageStandard": "c++14"`.
- Let the test runner compile a case with GCC, so that cases can show the two refusals of `tail-return`, and `constant-evaluation/reads-a-constant-that-is-not-constexpr`, that only GCC's output shows.
- Extract Method gives `internal-verification-failed` for a selection that uses a variable whose type names a local constant, such as `values` after `constexpr int length = 3; std::array<int, length> values;`: the parameter's type is written with `length`, which the new function doesn't see.
  Write the constant's value, or refuse as `type-not-nameable`.
