# To do

## Remaining work

- Performance benchmark (`perf/`): add the 100k project.
  Rename of `absl::Duration` in abseil-cpp (140,505 lines, 161 translation units) was killed for lack of memory on a 7 GB machine after 65 seconds.
  Try it on the GitHub runner (16 GB), or find a project of about 100,000 lines that fits, or reduce the tool's memory use.
- Make the tool standalone (see [principles](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/principles.md#standalone)): check on a clean machine that the release archives (static LLVM and clang) run with nothing installed.
- Refuse cleanly when the repo uses a language version the bundled analyzer cannot parse, and when the repo's build tool is missing but needed.
