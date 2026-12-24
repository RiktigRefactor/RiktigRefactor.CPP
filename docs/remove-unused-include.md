# Remove Unused Include

Remove Unused Include deletes an `#include` line that nothing needs:

```cpp
// Before
#include "shape.h"
#include "unused_type.h"

// After
#include "shape.h"
```

The cursor is on the `#include` line.
The whole line is deleted when the tool can show that removing it does not change what the program does.
The directive may be in a source file or in a header.

It re-parses every translation unit of the workspace without the line and requires that:

- the workspace still compiles;
- every name binds to the same declaration as before, which also catches overloads, specializations and operators found by argument-dependent lookup that only the header supplied;
- no name in the workspace is declared by the included files (including what they include) unless another include still provides it, so a header included a second time, or provided earlier by another header, can be removed;
- the same macros expand and the same conditional branches compile.

Compiling and binding are not enough, because a header can change the program without declaring a name that is used.
It refuses when an included file, or anything it includes:

- defines a function or variable with external linkage, which another translation unit may depend on;
- defines an object that runs code at startup or exit, a partial or explicit specialization, or a replacement of a global allocation function;
- uses `#undef`, `#pragma` other than `once`, or `__COUNTER__`.

Headers outside the workspace are refused unless they are on a short list of standard headers that only declare names, such as `<vector>`, `<string>`, `<cstdint>` and `<type_traits>`.
`<iostream>` and the other stream headers define objects that are initialized at startup, so they are never removed.

It also refuses when:

- the cursor is not on an `#include` line, or the directive is `#include_next`, `#import`, spans lines, or shares its line with other text;
- a comment shares the line, since the comment would be deleted;
- the header name comes from a macro;
- the directive is inside `#if`, `#ifdef` or `#ifndef` (the guard around a whole header does not count), because another configuration may need it;
- code after the directive uses `__LINE__`, `__COUNTER__` or `source_location`, which change when a line is removed.

## Command

Preview the removal of the include at line 3:

```shell
riktig-cpp remove-unused-include --workspace build/compile_commands.json --file src/foo.cpp --at 3:1 --experimental
```

See [the command line](command-line.md) for the options every command accepts.
