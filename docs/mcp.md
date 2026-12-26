# MCP server

`riktig-cpp mcp` runs a [Model Context Protocol](https://modelcontextprotocol.io/) server on stdin and stdout until its input ends, as the [specification](https://github.com/RiktigRefactor/riktigrefactor.spec/blob/main/library-cli-mcp-and-editor-interfaces.md#mcp) describes it.

```json
{ "mcpServers": { "riktig-cpp": { "command": "npx", "args": ["-y", "riktig-cpp", "mcp"] } } }
```

Until `riktig-cpp` is [on npm](../README.md#install), use the path of the binary as the command, with `"args": ["mcp"]`.
It serves clients of protocol versions 2026-07-28 and 2025-11-25.
It is a small server written for this tool, on LLVM's JSON library, so the tool gains no dependency.

## Tools

- One for each refactoring, named with `_` for `-`, such as `extract_method`, with the arguments `workspace`, `location`, `options` and `apply`.
  `workspace` is a `compile_commands.json` file or its directory, and should be an absolute path.
  Every refactoring is experimental, so `options.experimental` has to be `true`.
  A result that is a success has a suggested [commit message](command-line.md) as `commit`; the server itself makes no commits.
- `explain_refusal`: what a refusal or warning code means, and what to do about it.
- `list_refactorings`: each refactoring's name, summary and kind of location.

There is no `batch` tool, as the tool has no batch mode.

Every location requires `selectionPattern`; see [selection patterns](command-line.md#selection-patterns).
Without `apply: true` a call writes nothing.
A file is not written when it has changed since the tool read it, or is reached through a symbolic link that leads out of the workspace.
