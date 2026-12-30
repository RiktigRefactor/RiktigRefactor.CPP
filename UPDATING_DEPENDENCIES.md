# Updating dependencies

Dependabot updates the GitHub Actions, the dotnet tools in `.config/dotnet-tools.json`, and the .NET SDK in `global.json`.
Everything else is updated by hand:

- The tools in `.mise.toml` and `mise.lock`.
  `mise lock --bump` moves those requested as `latest`; for the others, change the version and run `mise lock`.
  The .NET SDK is not there: Mise installs the one in `global.json`.
- `gh` in `.mise.release.toml` and `mise.release.lock`, which only `./release` uses.
  Change the version and run `mise -E release lock gh`.
- clang and LLVM, as below.
- The npm version in `.github/workflows/release.yml`, which publishes with it.
- `VCPKG_COMMIT` in `.github/actions/build-and-test-with-static-llvm/action.yml`, the commit of the latest [vcpkg release](https://github.com/microsoft/vcpkg/releases).
- The runner images named in `.github/workflows`.
  `ubuntu-22.04` sets the oldest glibc that the Linux archives run on, and `MACOSX_DEPLOYMENT_TARGET` the oldest macOS, so raising either drops users.

## clang and LLVM

The tool is pinned to the clang version in `.mise.toml` because the tests verify its AST and binding behavior.
To move to a newer version:

1. Change the `conda:clangdev` and `conda:clang-format` versions in `.mise.toml`; `CMakeLists.txt` reads the version from there.
1. Run `mise lock`.
1. Check that `licenses/` still names what LLVM links in.
1. In `.github/scripts/fetch-static-llvm`, change `pinned_version` and the SHA256 sum of each archive.
   Choose a version for which [llvm-project](https://github.com/llvm/llvm-project/releases) has every archive that the script names.
1. Check that `.github/workflows/build-and-test.yml`, `.github/workflows/tidy-code.yml`, `build-and-test` and `tidy-code` name no version.
1. Run `./build-and-test` and fix what the new version changes.
   Commit it as `^ r`.
