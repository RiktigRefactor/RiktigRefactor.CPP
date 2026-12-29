# RiktigRefactor.Cpp

**Safe refactoring, built for AI agents.**

[![Build and test](https://github.com/RiktigRefactor/riktigrefactor.cpp/actions/workflows/build-and-test.yml/badge.svg)](https://github.com/RiktigRefactor/riktigrefactor.cpp/actions/workflows/build-and-test.yml)
![Status: early development](https://img.shields.io/badge/status-early%20development-orange)
[![npm](https://img.shields.io/npm/v/riktig-cpp)](https://www.npmjs.com/package/riktig-cpp)

*Riktig* means "correct" in Swedish/Norwegian.

RiktigRefactor is a family of refactoring tools that always preserve behavior, including in weird edge cases, in untested code, and in very large and complicated code.<!-- include: https://raw.githubusercontent.com/RiktigRefactor/.github/main/profile/about.include.md -->
The bar: select an arbitrary chunk in the middle of a 10,000-line method, extract a new method, and ship to production without worry.

When Riktig cannot prove a transformation is safe, it refuses with a clear reason instead of guessing.<!-- endInclude -->

This is the C++ implementation of the [RiktigRefactor specification](https://github.com/RiktigRefactor/riktigrefactor.spec).

<!-- toc -->
## Contents

  * [What it can do](#what-it-can-do)
    * [Rename](#rename)
    * [Extract Non-capturing Lambda / IIFE](#extract-non-capturing-lambda--iife)
    * [Extract Method](#extract-method)
    * [Make Method Static](#make-method-static)
    * [Move Static Member](#move-static-member)
    * [Convert Static Method to Instance Method](#convert-static-method-to-instance-method)
    * [Extract Object from Arguments](#extract-object-from-arguments)
    * [Extract Constant](#extract-constant)
    * [Extract Variable](#extract-variable)
    * [Inline Function](#inline-function)
    * [Replace Duplicate Method](#replace-duplicate-method)
    * [Replace Parameter with Value](#replace-parameter-with-value)
    * [Return from Each Branch](#return-from-each-branch)
    * [Unroll Loop](#unroll-loop)
    * [Change Comment](#change-comment)
    * [Remove Comment](#remove-comment)
  * [Using it](#using-it)
    * [Install](#install)
    * [Run](#run)
    * [AI agents](#ai-agents)
  * [Reporting issues](#reporting-issues)
  * [Building and testing](#building-and-testing)<!-- endToc -->

## What it can do

The tool has these refactorings:

| Refactoring | Status |
|---|:-:|
| [Rename](docs/rename.md) | 🟡 |
| [Extract Non-capturing Lambda / IIFE](docs/extract-iife.md) | 🟡 |
| [Extract Method](docs/extract-method.md) | 🟡 |
| [Make Method Static](docs/make-method-static.md) | 🟡 |
| [Move Static Member](docs/move-static-member.md) | 🟡 |
| [Convert Static Method to Instance Method](docs/convert-static-method-to-instance-method.md) | 🟡 |
| [Extract Object from Arguments](docs/extract-object-from-arguments.md) | 🟡 |
| [Replace Duplicate Method (C++: free function)](docs/replace-duplicate-method.md) | 🟡 |
| [Replace Parameter with Value](docs/replace-parameter-with-value.md) | 🟡 |
| [Return from Each Branch](docs/return-from-each-branch.md) | 🟡 |
| [Unroll Loop](docs/unroll-loop.md) | 🟡 |
| [Extract Constant](docs/extract-constant.md) | 🟡 |
| [Extract Variable](docs/extract-variable.md) | 🟡 |
| [Inline Function](docs/inline-function.md) | 🟡 |
| Move to Module Level | N/A: C++ functions and variables already live at namespace scope; see Move Static Member |
| Move to Module | N/A: C++ has no per-file module; Move Static Member moves between classes and namespaces |
| Extract Generator | N/A: needs C++23 `std::generator` coroutines, whose frames change object lifetimes |
| [Remove Dead Assignment](docs/remove-dead-assignment.md) | 🟡 |
| [Inline Variable](docs/inline-variable.md) | 🟡 |
| [Remove Unused Import (C++: `#include`)](docs/remove-unused-include.md) | 🟡 |
| [Introduce Guard Clause](docs/introduce-guard-clause.md) | 🟡 |
| [Change Comment](docs/change-comment.md) | 🟡 |
| [Remove Comment](docs/change-comment.md) | 🟡 |

✅ available · 🚧 in development · 🟡 experimental: may change behavior of your program · ❌ not yet · N/A not applicable to C++

### Rename

Rename renames a symbol and every reference to it across every translation unit in `compile_commands.json`, including the headers they include.

#### Before

<!-- snippet: rename-before -->
<a id='snippet-rename-before'></a>
```cpp
struct Size {
    int /*|*/w;
    int h;
};
```
<sup><a href='/tests/cases/rename/basic/field-with-initializers/input/main.cpp#L1-L6' title='Snippet source file'>snippet source</a> | <a href='#snippet-rename-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: rename-after -->
<a id='snippet-rename-after'></a>
```cpp
struct Size {
    int width;
    int h;
};
```
<sup><a href='/tests/cases/rename/basic/field-with-initializers/expected/main.cpp#L1-L6' title='Snippet source file'>snippet source</a> | <a href='#snippet-rename-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/rename.md](docs/rename.md).

### Extract Non-capturing Lambda / IIFE

Extract Non-capturing Lambda / IIFE wraps a selected expression, or whole statements of one block, in an immediately-invoked lambda.

#### Before

<!-- snippet: extract-iife-before -->
<a id='snippet-extract-iife-before'></a>
```cpp
auto total = /*[*/price * qty/*]*/;
```
<sup><a href='/tests/cases/extract-iife/expression/arithmetic/input/main.cpp#L4-L6' title='Snippet source file'>snippet source</a> | <a href='#snippet-extract-iife-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: extract-iife-after -->
<a id='snippet-extract-iife-after'></a>
```cpp
auto total = [](double price, int qty) { return price * qty; }(price, qty);
```
<sup><a href='/tests/cases/extract-iife/expression/arithmetic/expected/main.cpp#L4-L6' title='Snippet source file'>snippet source</a> | <a href='#snippet-extract-iife-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/extract-iife.md](docs/extract-iife.md).

### Extract Method

Extract Method moves a selected expression, or whole statements of one block, into a new function and calls it in their place.

#### Before

<!-- snippet: extract-method-before -->
<a id='snippet-extract-method-before'></a>
```cpp
double invoice(double subtotal, double rate) {
    double tax = /*[*/subtotal * rate/*]*/;
    return subtotal + tax;
}
```
<sup><a href='/tests/cases/extract-method/expression/arithmetic/input/main.cpp#L1-L6' title='Snippet source file'>snippet source</a> | <a href='#snippet-extract-method-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: extract-method-after -->
<a id='snippet-extract-method-after'></a>
```cpp
static double computeTax(double subtotal, double rate) {
    return subtotal * rate;
}

double invoice(double subtotal, double rate) {
    double tax = computeTax(subtotal, rate);
    return subtotal + tax;
}
```
<sup><a href='/tests/cases/extract-method/expression/arithmetic/expected/main.cpp#L1-L10' title='Snippet source file'>snippet source</a> | <a href='#snippet-extract-method-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/extract-method.md](docs/extract-method.md).

### Make Method Static

Make Method Static turns an instance member function into a static one, with the receiver as its first parameter.

#### Before

<!-- snippet: make-method-static-before -->
<a id='snippet-make-method-static-before'></a>
```cpp
double /*|*/total(int qty) const { return price * qty; }
```
<sup><a href='/tests/cases/make-method-static/basic/const-method/input/main.cpp#L3-L5' title='Snippet source file'>snippet source</a> | <a href='#snippet-make-method-static-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: make-method-static-after -->
<a id='snippet-make-method-static-after'></a>
```cpp
static double total(const Order &self, int qty) { return self.price * qty; }
```
<sup><a href='/tests/cases/make-method-static/basic/const-method/expected/main.cpp#L3-L5' title='Snippet source file'>snippet source</a> | <a href='#snippet-make-method-static-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/make-method-static.md](docs/make-method-static.md).

### Move Static Member

Move Static Member moves a static member function or `constexpr` static data member to another class, or a namespace-scope function or `constexpr` variable to another namespace, and updates every reference.

#### Before

<!-- snippet: move-static-member-before -->
<a id='snippet-move-static-member-before'></a>
```cpp
static double /*|*/total(const Order &self, int qty) { return self.quantity * qty * rate; }
```
<sup><a href='/tests/cases/move-static-member/basic/static-method-to-class/input/main.cpp#L5-L7' title='Snippet source file'>snippet source</a> | <a href='#snippet-move-static-member-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: move-static-member-after -->
<a id='snippet-move-static-member-after'></a>
```cpp
static double total(const Order &self, int qty) { return self.quantity * qty * Order::rate; }
```
<sup><a href='/tests/cases/move-static-member/basic/static-method-to-class/expected/main.cpp#L11-L13' title='Snippet source file'>snippet source</a> | <a href='#snippet-move-static-member-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/move-static-member.md](docs/move-static-member.md).

### Convert Static Method to Instance Method

Convert Static Method to Instance Method is the inverse of Make Method Static: a parameter of a static member function that is a reference to its own class becomes the receiver.

#### Before

<!-- snippet: convert-static-method-to-instance-method-before -->
<a id='snippet-convert-static-method-to-instance-method-before'></a>
```cpp
static double /*|*/total(const Order &order, int qty) {
```
<sup><a href='/tests/cases/convert-to-instance-method/basic/const-reference-receiver/input/main.cpp#L4-L6' title='Snippet source file'>snippet source</a> | <a href='#snippet-convert-static-method-to-instance-method-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: convert-static-method-to-instance-method-after -->
<a id='snippet-convert-static-method-to-instance-method-after'></a>
```cpp
double total(int qty) const {
```
<sup><a href='/tests/cases/convert-to-instance-method/basic/const-reference-receiver/expected/main.cpp#L4-L6' title='Snippet source file'>snippet source</a> | <a href='#snippet-convert-static-method-to-instance-method-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/convert-static-method-to-instance-method.md](docs/convert-static-method-to-instance-method.md).

### Extract Object from Arguments

Extract Object from Arguments groups adjacent parameters of a function into a new aggregate type.

#### Before

<!-- snippet: extract-object-from-arguments-before -->
<a id='snippet-extract-object-from-arguments-before'></a>
```cpp
double /*|*/quote(int code, double price, int qty = 1) { return code + price * qty; }
```
<sup><a href='/tests/cases/extract-object-from-arguments/basic/default-omitted-at-some-calls/input/main.cpp#L3-L5' title='Snippet source file'>snippet source</a> | <a href='#snippet-extract-object-from-arguments-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: extract-object-from-arguments-after -->
<a id='snippet-extract-object-from-arguments-after'></a>
```cpp
double quote(int code, QuoteLine line) { return code + line.price * line.qty; }
```
<sup><a href='/tests/cases/extract-object-from-arguments/basic/default-omitted-at-some-calls/expected/main.cpp#L8-L10' title='Snippet source file'>snippet source</a> | <a href='#snippet-extract-object-from-arguments-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/extract-object-from-arguments.md](docs/extract-object-from-arguments.md).

### Extract Constant

Extract Constant moves a number, character, boolean or string literal in a function body to a `constexpr` variable before the function that holds it, and writes the constant's name in its place.

#### Before

<!-- snippet: extract-constant-before -->
<a id='snippet-extract-constant-before'></a>
```cpp
int to_minutes(int seconds) {
    return seconds / /*[*/60/*]*/;
}
```
<sup><a href='/tests/cases/extract-constant/documentation/seconds-in-minute/input/main.cpp#L1-L6' title='Snippet source file'>snippet source</a> | <a href='#snippet-extract-constant-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: extract-constant-after -->
<a id='snippet-extract-constant-after'></a>
```cpp
constexpr int seconds_per_minute = 60;

int to_minutes(int seconds) {
    return seconds / seconds_per_minute;
}
```
<sup><a href='/tests/cases/extract-constant/documentation/seconds-in-minute/expected/main.cpp#L1-L8' title='Snippet source file'>snippet source</a> | <a href='#snippet-extract-constant-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/extract-constant.md](docs/extract-constant.md).

### Extract Variable

Extract Variable assigns a scalar expression to a new `auto` variable declared right before its statement, and uses the variable in its place, when the statement evaluates the expression once and nothing evaluated before it depends on it.

#### Before

<!-- snippet: extract-variable-before -->
<a id='snippet-extract-variable-before'></a>
```cpp
return /*[*/price * qty/*]*/ + shipping;
```
<sup><a href='/tests/cases/extract-variable/basic/documentation-example/input/main.cpp#L2-L4' title='Snippet source file'>snippet source</a> | <a href='#snippet-extract-variable-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: extract-variable-after -->
<a id='snippet-extract-variable-after'></a>
```cpp
auto subtotal = price * qty;
return subtotal + shipping;
```
<sup><a href='/tests/cases/extract-variable/basic/documentation-example/expected/main.cpp#L2-L5' title='Snippet source file'>snippet source</a> | <a href='#snippet-extract-variable-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/extract-variable.md](docs/extract-variable.md).

### Inline Function

Inline Function replaces one call of a simple function with its returned expression, assigning the arguments to new locals named after the parameters.

#### Before

<!-- snippet: inline-function-before -->
<a id='snippet-inline-function-before'></a>
```cpp
int fence = /*|*/perimeter(w, h) + 1;
```
<sup><a href='/tests/cases/inline-function/documentation/perimeter/input/main.cpp#L8-L10' title='Snippet source file'>snippet source</a> | <a href='#snippet-inline-function-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: inline-function-after -->
<a id='snippet-inline-function-after'></a>
```cpp
int width = w;
int height = h;
int fence = (2 * (width + height)) + 1;
```
<sup><a href='/tests/cases/inline-function/documentation/perimeter/expected/main.cpp#L8-L12' title='Snippet source file'>snippet source</a> | <a href='#snippet-inline-function-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/inline-function.md](docs/inline-function.md).

### Replace Duplicate Method

Replace Duplicate Method redirects every call of a function to an identical function and deletes the duplicate.

#### Before

<!-- snippet: replace-duplicate-method-before -->
<a id='snippet-replace-duplicate-method-before'></a>
```cpp
int /*keep:|*/area(int width, int height) {
    return width * height;
}

int /*|*/surface(int w, int h) {
    return w * h;
}

int roomSize() {
    return surface(3, 4);
}
```
<sup><a href='/tests/cases/replace-duplicate-method/basic/documentation-example/input/main.cpp#L1-L13' title='Snippet source file'>snippet source</a> | <a href='#snippet-replace-duplicate-method-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: replace-duplicate-method-after -->
<a id='snippet-replace-duplicate-method-after'></a>
```cpp
int area(int width, int height) {
    return width * height;
}

int roomSize() {
    return area(3, 4);
}
```
<sup><a href='/tests/cases/replace-duplicate-method/basic/documentation-example/expected/main.cpp#L1-L9' title='Snippet source file'>snippet source</a> | <a href='#snippet-replace-duplicate-method-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/replace-duplicate-method.md](docs/replace-duplicate-method.md).

### Replace Parameter with Value

Replace Parameter with Value removes a parameter that every call passes the same literal for, and declares it as the first local of the function.

#### Before

<!-- snippet: replace-parameter-with-value-before -->
<a id='snippet-replace-parameter-with-value-before'></a>
```cpp
double discounted(double price, double /*|*/rate) {
    return price * (1 - rate);
}

double total() {
    return discounted(100, 0.5) + discounted(30, 0.5);
}
```
<sup><a href='/tests/cases/replace-parameter-with-value/docs/example/input/main.cpp#L1-L9' title='Snippet source file'>snippet source</a> | <a href='#snippet-replace-parameter-with-value-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: replace-parameter-with-value-after -->
<a id='snippet-replace-parameter-with-value-after'></a>
```cpp
double discounted(double price) {
    double rate = 0.5;
    return price * (1 - rate);
}

double total() {
    return discounted(100) + discounted(30);
}
```
<sup><a href='/tests/cases/replace-parameter-with-value/docs/example/expected/main.cpp#L1-L10' title='Snippet source file'>snippet source</a> | <a href='#snippet-replace-parameter-with-value-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/replace-parameter-with-value.md](docs/replace-parameter-with-value.md).

### Return from Each Branch

Return from Each Branch turns the assignments that end each branch of an if / else chain into `return` statements, and deletes the `return` after the chain.

#### Before

<!-- snippet: return-from-each-branch-before -->
<a id='snippet-return-from-each-branch-before'></a>
```cpp
int score(int points, bool bonus) {
    int result = 10;
    if (points < 5) {
        result = points;
    } else if (bonus) {
        result = result + points * 2;
    } else {
        result = points;
    }
    return /*|*/result;
}
```
<sup><a href='/tests/cases/return-from-each-branch/basic/documentation-example/input/main.cpp#L1-L13' title='Snippet source file'>snippet source</a> | <a href='#snippet-return-from-each-branch-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: return-from-each-branch-after -->
<a id='snippet-return-from-each-branch-after'></a>
```cpp
int score(int points, bool bonus) {
    int result = 10;
    if (points < 5) {
        return points;
    } else if (bonus) {
        return result + points * 2;
    } else {
        return points;
    }
}
```
<sup><a href='/tests/cases/return-from-each-branch/basic/documentation-example/expected/main.cpp#L1-L12' title='Snippet source file'>snippet source</a> | <a href='#snippet-return-from-each-branch-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/return-from-each-branch.md](docs/return-from-each-branch.md).

### Unroll Loop

Unroll Loop replaces a loop that runs a small, known number of times with one block per iteration, each declaring its own copy of the loop variable.

#### Before

<!-- snippet: unroll-loop-before -->
<a id='snippet-unroll-loop-before'></a>
```cpp
/*|*/for (int i = 0; i < 3; ++i) {
    out += std::to_string(i);
}
```
<sup><a href='/tests/cases/unroll-loop/basic/counting-loop/input/main.cpp#L5-L9' title='Snippet source file'>snippet source</a> | <a href='#snippet-unroll-loop-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: unroll-loop-after -->
<a id='snippet-unroll-loop-after'></a>
```cpp
{
    int i = 0;
    out += std::to_string(i);
}
{
    int i = 1;
    out += std::to_string(i);
}
{
    int i = 2;
    out += std::to_string(i);
}
```
<sup><a href='/tests/cases/unroll-loop/basic/counting-loop/expected/main.cpp#L5-L18' title='Snippet source file'>snippet source</a> | <a href='#snippet-unroll-loop-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/unroll-loop.md](docs/unroll-loop.md).

### Change Comment

Change Comment replaces a comment with another one, and proves that the program stays the same.
The tool makes no claim that the new text is true.

#### Before

<!-- snippet: change-comment-before -->
<a id='snippet-change-comment-before'></a>
```cpp
/*[*/// get the rows
// and sort them/*]*/
std::ranges::sort(rows, {}, &std::string::size);
```
<sup><a href='/tests/cases/change-comment/basic/documentation-example/input/main.cpp#L8-L12' title='Snippet source file'>snippet source</a> | <a href='#snippet-change-comment-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: change-comment-after -->
<a id='snippet-change-comment-after'></a>
```cpp
// Rows of the same size can come in any order.
std::ranges::sort(rows, {}, &std::string::size);
```
<sup><a href='/tests/cases/change-comment/basic/documentation-example/expected/main.cpp#L8-L11' title='Snippet source file'>snippet source</a> | <a href='#snippet-change-comment-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/change-comment.md](docs/change-comment.md).

### Remove Comment

Remove Comment deletes a comment, with the lines or the whitespace that it leaves behind, and proves that the program stays the same.

#### Before

<!-- snippet: remove-comment-before -->
<a id='snippet-remove-comment-before'></a>
```cpp
return rows.back().size(); /*[*/// last one/*]*/
```
<sup><a href='/tests/cases/remove-comment/basic/documentation-example/input/main.cpp#L9-L11' title='Snippet source file'>snippet source</a> | <a href='#snippet-remove-comment-before' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

#### After

<!-- snippet: remove-comment-after -->
<a id='snippet-remove-comment-after'></a>
```cpp
return rows.back().size();
```
<sup><a href='/tests/cases/remove-comment/basic/documentation-example/expected/main.cpp#L9-L11' title='Snippet source file'>snippet source</a> | <a href='#snippet-remove-comment-after' title='Start of snippet'>anchor</a></sup>
<!-- endSnippet -->

See more details in [docs/change-comment.md](docs/change-comment.md).

## Using it

### Install

```shell
npm install --global riktig-cpp
riktig-cpp skill
```

Or run it without installing: `npx -y riktig-cpp skill`.
npm installs a prebuilt binary for Linux (glibc), macOS or Windows, on x64 or arm64; nothing is compiled.
The releases so far are all prereleases.

You can also install without npm.
Each [GitHub release](https://github.com/RiktigRefactor/riktigrefactor.cpp/releases) has an archive for Linux, macOS and Windows, on x64 and arm64.
Download the archive for your system, unpack it, and put its `bin` directory on your `PATH`.
Keep `bin` and `lib` together: the tool finds clang's built-in headers in `lib`.
The standard library and other headers that your code includes must be installed, as for compiling it.

### Run

```shell
riktig-cpp rename --workspace build/compile_commands.json --file src/foo.cpp --at 12:5 --new-name count --experimental
```

See [the command line](docs/command-line.md) for the options, exit codes and refusal codes.

### AI agents

`riktig-cpp install` prints instructions for your AI agent to install a `riktig-cpp` skill, so it knows to use the tool; give them to your agent.
The skill runs `riktig-cpp skill`, which prints the instructions for AI agents (`SKILL.md`) that match the installed version.

`riktig-cpp mcp` is a [Model Context Protocol](https://modelcontextprotocol.io/) server.
To set it up, add this to your MCP client's configuration, as below; see [the MCP server](docs/mcp.md) for more.

```json
{ "mcpServers": { "riktig-cpp": { "command": "npx", "args": ["-y", "riktig-cpp", "mcp"] } } }
```

## Reporting issues

Report a problem at <https://github.com/RiktigRefactor/RiktigRefactor.CPP/issues/new/choose>.
`riktig-cpp report-issue` prints a draft issue body with the tool, version and environment filled in.
It sends nothing: fill it in, cut the case down to a small standalone program, and file it yourself, for example with `gh issue create --repo RiktigRefactor/RiktigRefactor.CPP --title "..." --body-file <file>`.
AI agents should show the person the complete text and file it only with their approval.

Run `riktig-cpp doctor --workspace build/compile_commands.json` to check that the tool can work in a workspace, and why not.
It changes nothing.

## Building and testing

```shell
./build-and-test
```

For more information, see [CONTRIBUTING.md](CONTRIBUTING.md).
