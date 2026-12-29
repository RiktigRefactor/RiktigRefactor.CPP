# Change Comment and Remove Comment

These refactorings are [experimental](command-line.md): they need `--experimental`.

Change Comment replaces a comment with another one, and Remove Comment deletes it; both prove that the program stays the same.
The tool makes no claim that the new text is true, or that the old comment was not needed.
See the [specification's page](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/refactorings/change-comment.md).

## Before

```cpp
std::size_t widest(std::vector<std::string> rows) {
    // get the rows
    // and sort them

    // sort rows by length
    std::ranges::sort(rows, {}, &std::string::size);
    return rows.back().size(); // last one
}
```

## After

Change Comment of the first comment to `// Rows of the same size can come in any order.`, and Remove Comment of the other two:

```cpp
std::size_t widest(std::vector<std::string> rows) {
    // Rows of the same size can come in any order.

    std::ranges::sort(rows, {}, &std::string::size);
    return rows.back().size();
}
```

## One whole comment

The range is exactly one whole comment, which is one of these:

- A block comment, such as `/* … */`, `/** … */` or `/*! … */`.
- All line comments on consecutive lines that start in the same column, where only the first may have code before it.
  So comments after code on consecutive lines are separate.
  Those with `//`, with `///` and with `//!` don't form one comment together.
  A banner such as `////////` belongs to the `//` comments.
- One line comment that [another tool](#comments-that-other-tools-read) reads, so `// NOLINTNEXTLINE` between two other lines makes three comments.

A line comment that ends in a backslash goes on in the next line, which is then a part of it.
A range that covers less or more is refused, and the refusal shows the whole comment at its start.
To drop only some lines, use Change Comment with all of it, and give the lines that stay.

A comment can be on the line of a directive, as in `#endif // WIDE`.
The text of `#error`, `#warning`, `#pragma region`, `#pragma mark` and directives that the tool does not know is not a comment, and neither are the slashes in `#include <sys//types.h>`.

## Layout

Change Comment puts the new text where the old comment was.
Its further lines lose the indentation that they have in common, and start in the column of the comment; those of a block comment get one more space where they all start with `*`.
Line breaks become those of the file.

Remove Comment deletes what the comment leaves behind:

- A comment alone on its lines goes with those lines.
  Of the blank lines before and after it, only the larger group stays, and none at the start or the end of the file.
  In a macro definition, a line goes with its backslash.
- A comment after code goes with the whitespace before it.
- A comment before the code of its line goes with the whitespace after it.
- A comment inside code goes with the whitespace on both sides after `(` or `[` and before `)`, `]`, `;` or `,`.
  Elsewhere it goes with the whitespace before it where there is whitespace on both sides, and alone where there is whitespace on one side only, which stays.
- One space stays where the code would otherwise be other code, as in `return/* the count */total;`.
  So it does in a directive, as in `#define F/**/(x)`, and in the arguments of a macro, where `#x` makes a space of a comment: `assert(f(/* x */ 4))` becomes `assert(f( 4))`.

## Why it preserves behavior

- The file has the same tokens and directives before preprocessing, so the edit changes nothing in any configuration.
- In a directive and in the arguments of a macro, whether there is whitespace between two tokens stays the same.
  A name counts as that of a macro when any file that a translation unit reads defines it, also in code that conditional compilation skips.
- After preprocessing, every translation unit that includes the file has the same tokens, and it still compiles.
  Line numbers are left out of this comparison.
- What compilers read in different ways is refused: a line comment that ends in a backslash with whitespace after it, which goes on in the next line for GCC and Clang and not for MSVC, a carriage return that is not a part of a line break, a control character in the new text, and a new text that is not ASCII in a file that the compiler can read in another encoding than UTF-8.

A program that reads its own source, or depends on [line numbers](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/limitations.md#line-numbers-change), can notice the edit.
That includes a name that a macro makes of `__LINE__`.
`--allow-caller-info-changes` has nothing to allow: the text that a macro such as `assert` makes of its argument stays the same.

A changed comment can add or remove a warning, such as that of `-Wimplicit-fallthrough`, which GCC leaves out where it reads `// fall through`, or of `-Wdocumentation`.
A warning is no reason to refuse.
A build that makes it an error can fail: the tool sees only the errors of its own Clang.

### Language versions and conditional compilation

Which text is a comment depends on the language version, such as on raw strings, digit separators and trigraphs, and not on macros.
So the tokens are compared as each translation unit that includes the file reads them, and where there is a trigraph, also with and without support for trigraphs.
The comment has to be the same one in all of them.

C++ [replaces comments before it executes directives](https://eel.is/c++draft/lex.phases), also in code that is skipped.
So a line `#else` inside a comment is a directive in no configuration, unlike in C#, and an `#if` in the file is no reason to refuse.
But a comment in code that every translation unit skips is refused, since nothing shows there which names are macros.
It is enough when one of them compiles the code around the comment.

## Comments that programs make code of

No C++ compiler reads a comment for anything but warnings.
But some builds make code from comments, so changing, removing or writing such a comment is refused with `comment-read-by-language`.

| Comment | Read by | Source |
| --- | --- | --- |
| `/*< skip >*/` | glib-mkenums, for the names of enumerators | [glib-mkenums](https://github.com/GNOME/glib/blob/main/docs/reference/gobject/glib-mkenums.rst) |
| `// The price of one.` | the Unreal Header Tool, for tooltips, in every file that includes a `.generated.h` | [Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/metadata-specifiers-in-unreal-engine) |

The tool does not know a generator of the project itself, or one that takes the documentation of a library from its comments, such as for a Python module.

## Comments that other tools read

The program is the same without them, so the refactoring goes on, with the warning `tool-may-read-comment` when the old or the new comment looks like one of these.
They are found anywhere in a comment, as in `// why // NOLINT`.
The tool does not know every such comment, so having no warning proves nothing.

| Comment | Read by | Source |
| --- | --- | --- |
| `// NOLINT` | a linter | [clang-tidy](https://clang.llvm.org/extra/clang-tidy/#suppressing-undesired-diagnostics), [cpplint](https://github.com/cpplint/cpplint/blob/develop/cpplint.py) |
| `// NOLINTNEXTLINE(misc-const-correctness)` | a linter | [clang-tidy](https://clang.llvm.org/extra/clang-tidy/#suppressing-undesired-diagnostics) |
| `// NOLINTBEGIN` | a linter | [clang-tidy](https://clang.llvm.org/extra/clang-tidy/#suppressing-undesired-diagnostics) |
| `// NOLINTEND` | a linter | [clang-tidy](https://clang.llvm.org/extra/clang-tidy/#suppressing-undesired-diagnostics) |
| `/*width=*/` | a linter | [clang-tidy](https://clang.llvm.org/extra/clang-tidy/checks/bugprone/argument-comment.html) |
| `// IWYU pragma: keep` | a linter | [include-what-you-use](https://github.com/include-what-you-use/include-what-you-use/blob/master/docs/IWYUPragmas.md) |
| `// cppcheck-suppress nullPointer` | a linter | [Cppcheck](https://github.com/danmar/cppcheck/blob/main/man/manual.md) |
| `//-V547` | a linter | [PVS-Studio](https://pvs-studio.com/en/docs/manual/0017/) |
| `// coverity[dead_error_line]` | a linter | [Coverity](https://scan.coverity.com/tune) |
| `// codechecker_suppress [all] why` | a linter | [CodeChecker](https://github.com/Ericsson/codechecker/blob/master/docs/analyzer/user_guide.md) |
| `// NOSONAR` | a linter | [SonarQube](https://docs.sonarsource.com/sonarqube-server/latest/user-guide/issues/managing/) |
| `// skipcq: CXX-W1000` | a linter | [DeepSource](https://deepsource.com/blog/releases-silence-issues-in-code) |
| `//lint -e534` | a linter | [PC-lint](https://pclintplus.com/) |
| `// ReSharper disable once CppUnusedParameter` | a linter | [ReSharper](https://www.jetbrains.com/help/resharper/Code_Analysis__Configuring_Warnings.html) |
| `// noinspection CppUnusedParameter` | a linter | [CLion](https://www.jetbrains.com/help/clion/disabling-and-enabling-inspections.html) |
| `// @suppress("Unused")` | a linter | [Eclipse CDT](https://github.com/eclipse-cdt/cdt/blob/main/codan/org.eclipse.cdt.codan.core.cxx/src/org/eclipse/cdt/codan/core/cxx/model/AbstractIndexAstChecker.java) |
| `// LINT.IfChange` | a linter | [Chromium OS](https://www.chromium.org/chromium-os/developer-library/guides/development/keep-files-in-sync/) |
| `/* NOTREACHED */` | a linter | [FreeBSD's lint](https://man.freebsd.org/cgi/man.cgi?query=lint&manpath=FreeBSD+11.0-RELEASE) |
| `// fall through` | a compiler that warns | [GCC](https://github.com/gcc-mirror/gcc/blob/master/libcpp/lex.cc) |
| `// clang-format off` | a formatter | [ClangFormat](https://clang.llvm.org/docs/ClangFormatStyleOptions.html) |
| `/* *INDENT-OFF* */` | a formatter | [Artistic Style](https://astyle.sourceforge.net/astyle.html), [Uncrustify](https://github.com/uncrustify/uncrustify/blob/master/src/options.h) |
| `// *NOPAD*` | a formatter | [Artistic Style](https://astyle.sourceforge.net/astyle.html) |
| `// @formatter:off` | a formatter | [CLion](https://www.jetbrains.com/help/idea/reformat-and-rearrange-code.html) |
| `// LCOV_EXCL_LINE` | a coverage tool | [LCOV](https://github.com/linux-test-project/lcov/blob/master/bin/geninfo) |
| `// GCOV_EXCL_START` | a coverage tool | [gcovr](https://github.com/gcovr/gcovr/blob/main/doc/source/guide/exclusion-markers.rst) |
| `// GCOVR_EXCL_STOP` | a coverage tool | [gcovr](https://github.com/gcovr/gcovr/blob/main/doc/source/guide/exclusion-markers.rst) |
| `// nosemgrep` | a security scanner | [Semgrep](https://semgrep.dev/docs/ignoring-files-folders-code) |
| `// codeql[cpp/weak-crypto]` | a security scanner | [CodeQL](https://github.com/github/codeql/blob/main/shared/util/codeql/util/suppression/AlertSuppression.qll) |
| `// flawfinder: ignore` | a security scanner | [Flawfinder](https://github.com/david-a-wheeler/flawfinder) |
| `// gitleaks:allow` | a security scanner | [Gitleaks](https://github.com/gitleaks/gitleaks) |
| `// pragma: allowlist secret` | a security scanner | [detect-secrets](https://github.com/Yelp/detect-secrets) |
| `// cspell:ignore riktig` | a spelling checker | [CSpell](https://cspell.org/docs/Configuration/document-settings) |
| `// codespell:ignore` | a spelling checker | [codespell](https://github.com/codespell-project/codespell) |
| `// SPDX-License-Identifier: MIT` | a license scanner | [SPDX](https://spdx.dev/learn/handling-license-info/) |
| `/// @{` | a documentation tool | [Doxygen](https://www.doxygen.nl/manual/grouping.html) |
| `/// @cond INTERNAL` | a documentation tool | [Doxygen](https://www.doxygen.nl/manual/commands.html) |
| `//! [Totals]` | a documentation tool | [Doxygen](https://www.doxygen.nl/manual/commands.html) |
| `// begin-snippet: totals` | a documentation tool | [MarkdownSnippets](https://www.nuget.org/packages/MarkdownSnippets.Tool) |
| `// end-snippet` | a documentation tool | [MarkdownSnippets](https://www.nuget.org/packages/MarkdownSnippets.Tool) |
| `// [START totals]` | a documentation tool | [Google Cloud's samples](https://github.com/GoogleCloudPlatform/cpp-samples) |
| `// tag::totals[]` | a documentation tool | [Asciidoctor](https://docs.asciidoctor.org/asciidoc/latest/directives/include-tagged-regions/) |
| `// @@protoc_insertion_point(includes)` | a code generator | [Protocol Buffers](https://github.com/protocolbuffers/protobuf/blob/main/src/google/protobuf/compiler/plugin.proto) |
| `/* USER CODE BEGIN Includes */` | a code generator | [STM32CubeMX](https://github.com/STMicroelectronics/STM32CubeF4) |
| `//{{AFX_MSG(OrderDialog)` | a code generator | the class wizard of MFC |
| `//: The title of the window` | a translation tool | [Qt Linguist](https://doc.qt.io/qt-6/i18n-source-translation.html) |
| `//% "Totals"` | a translation tool | [Qt Linguist](https://doc.qt.io/qt-6/linguist-id-based-i18n.html) |
| `// RUN: %clang -c %s` | a test runner | [lit](https://llvm.org/docs/CommandGuide/lit.html) |
| `// expected-error {{no width}}` | a test runner | [clang -verify](https://clang.llvm.org/docs/InternalsManual.html) |
| `// vim: set ts=4:` | an editor | [Vim](https://vimhelp.org/options.txt.html) |
| `// Totals {{{1` | an editor | [Vim](https://vimhelp.org/fold.txt.html) |
| `// -*- C++ -*-` | an editor | [Emacs](https://github.com/emacs-mirror/emacs/blob/master/doc/emacs/custom.texi) |
| `// #region Totals` | an editor | [Visual Studio Code](https://code.visualstudio.com/docs/editing/codebasics) |

`TODO` and the like, which editors list, are not recognized, and neither is a documentation comment as such.

## What is refused

| Code | Reason |
| --- | --- |
| `not-one-whole-comment` | The range is not exactly one whole comment. |
| `new-text-not-one-comment` | The new text is empty, or would not be one whole comment in the file: it has a line that is no comment, ends early, is a `//` comment where code follows, ends in a backslash, or joins a comment beside it. |
| `comment-unchanged` | The comment has the new text already. |
| `comment-read-by-language` | A [program makes code](#comments-that-programs-make-code-of) of the old or the new comment. |
| `preprocessor-region` | Every translation unit skips the code around the comment. |
| `code-would-change` | The compiler would read other code, or could read the new comment in another encoding. |
| `would-introduce-errors` | A translation unit would not compile, such as with an assertion about `__LINE__`. |
| `unsupported-layout` | The file has a comment or line break that compilers or language versions read in different ways. |
| `invalid-location` | No translation unit in `compile_commands.json` reads the file. |
| `generated-code`, `several-file-names`, `unsupported-language` | The file is generated, has several names, or is compiled as C, as in the other refactorings. |

## Commit message

The [suggested message](command-line.md) starts with `. c`, for a change of comments only.
It names the declaration directly below the comment, or else the innermost one around it, or else the file.
A local variable does not count as a declaration here.

## Command

```shell
riktig-cpp change-comment --workspace build/compile_commands.json --file src/rows.cpp --selection-pattern "(// get the rows\n    // and sort them)" --new-text "// Rows of the same size can come in any order." --experimental
riktig-cpp remove-comment --workspace build/compile_commands.json --file src/rows.cpp --selection-pattern "(// last one)" --experimental
```

`--new-text -` reads the new comment from stdin, as UTF-8, since not every shell can give an argument of several lines.

See [the command line](command-line.md) for the options every command accepts.
