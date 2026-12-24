# To do

## Remaining work

- Rename refuses `preprocessor-region` when the name also appears in a region that conditional compilation skips (`absl::Duration` in abseil-cpp), so the 100k performance project renames `absl::TimeZone`.
  A rename in abseil-cpp (161 translation units) was killed for lack of memory on a 7 GB machine, so the benchmark needs the 16 GB CI runner for it; reduce the tool's memory use to run it locally.
- Make the tool standalone (see [principles](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/correctness-and-refusal-principles.md#standalone)): check on a clean machine that the release archives (static LLVM and clang) run with nothing installed.
- Refuse cleanly when the repo uses a language version the bundled analyzer cannot parse, and when the repo's build tool is missing but needed.
- Fix two bugs of Extract Method and Extract Non-capturing Lambda / IIFE for a selection without `return` that ends the function's body:
  - An outer destructor can read a selected local after its storage has ended.
    `G g; /*[*/int r = k + 1; g.p = &r;/*]*/`, where `~G` reads `*p`, is accepted, and prints garbage at `-O2`.
    `SelectionAnalysis::checkDestructionAroundReturn` refuses the same with a `return`.
  - `throw k;` as the end of a function that returns a value is accepted, but the call of the new `void` function then ends it, which `-Werror=return-type` rejects.
- Refuse `/*[*/throw x;/*]*/` of an outer class object with a code of its own: it gives `internal-verification-failed`.
- Extract Method leaves `constexpr` out of a new function that calls a function that is not `constexpr`, also when the enclosing function (or lambda) is a constant for some arguments: a static variable initialized with such a call silently gets dynamic initialization (seen with `int s = f(1);`).
  Only a selection that returns from a `constexpr` function is handled.
- Refuse Extract Non-capturing Lambda / IIFE in a `constexpr` function before C++17 with a code of its own: a lambda is not constant there, and it gives `internal-verification-failed`.
- Accept a selection that returns, by name, an outer variable of a trivially copyable aggregate type, as the specification allows: the check of the result sees the copy constructor take the place of the move constructor.
- Extract Method refuses a destructor that is defined in its class without `virtual` ("must start its line"), and gives `internal-verification-failed` for one defined outside: clang's source range of a destructor starts after the `~`.
- Add a case for the `copy-elision` refusal before C++17, with `"languageStandard": "c++14"`.
- Let the test runner compile a case with GCC, so that cases can show the two refusals of `tail-return` that only GCC's output shows.
- Extract Method and Extract Non-capturing Lambda / IIFE make a local constant a parameter, which changes what is evaluated at compile time:
  `const int k = 5; /*[*/const int m = k + (std::is_constant_evaluated() ? 1 : 2); r = m;/*]*/` is accepted and gives 7 instead of 6, with or without `return`,
  and `/*[*/int a[k]; a[0] = 1; return a[0];/*]*/` is accepted with a variable-length array, which is not standard C++.
- The Tidy Code workflow often reaches its 15-minute limit in `./tidy-code`; raise the limit or make it faster.
