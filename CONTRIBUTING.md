# Contributing

See [building and testing](docs/building-and-testing.md) for the toolchain, the test cases, and how they cite the C++ standard.

## Publishing to npm

`npm/pack.js` makes `riktig-cpp`, which holds a launcher, and one `@riktigrefactor/cpp-<platform>-<arch>` package per platform, which holds the binary of the release archive.
`npm/test-package.js` installs them and runs them; CI does that on Linux, macOS and Windows.
The Release workflow publishes them with [npm trusted publishing](https://docs.npmjs.com/trusted-publishers), only when run by hand with the repository variable `NPM_PUBLISH` set to `true`.

The first publication is by hand, because npm only lets a package that exists trust a workflow:

1. Create the npm organization `riktigrefactor`, and turn on two-factor authentication for your account.
2. Take the packages of the newest run of Release on `main`: `gh run download RUN_ID --pattern 'npm-*' --dir npm-packages`.
3. `npm login`, then publish the seven files, the platform packages first:
   `for f in npm-packages/*/riktigrefactor-cpp-*.tgz npm-packages/*/riktig-cpp-*.tgz; do npm publish "./$f" --access public --tag next; done`
4. Let the workflow publish from now on (needs npm 11.15 or later):
   `for p in riktig-cpp @riktigrefactor/cpp-{linux,darwin,win32}-{x64,arm64}; do npm trust github "$p" --repo RiktigRefactor/RiktigRefactor.CPP --file release.yml --allow-publish; done`
5. `gh variable set NPM_PUBLISH --body true --repo RiktigRefactor/RiktigRefactor.CPP`

## Commit messages

Commits use [Arlo's Commit Notation](https://github.com/RefactoringCombos/ArlosCommitNotation).

Uppercase intentions mean a user-facing change; lowercase means the change is not user-facing.
For example, `^ F` adds a feature users can see, and `. r` is a refactoring.

### Extension intentions

This project uses these [extension intentions](https://github.com/RefactoringCombos/ArlosCommitNotation/blob/main/Extension%20Intentions.md):

| Prefix | Name | Intention |
|---|---|---|
| `t` | Test-only | Change automated tests without changing product code, such as adding an edge-case test. |
| `a` | Auto | Automatic formatting, code generation, or similar tasks. |
| `e` | Environment | Development setup and tooling changes that don't affect program behavior, such as CI, linting, and dependency-update configuration. |

Dependency updates use `^ r` for libraries and toolchains, and `. e` for CI actions.
