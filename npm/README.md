# riktig-cpp

Behavior-preserving refactorings for C++, built for AI agents.
When it cannot prove that a change is safe, it refuses with a reason.
Every refactoring is still experimental.
The releases so far are all prereleases.

```shell
npm install --global riktig-cpp
riktig-cpp skill
```

Or run it without installing: `npx -y riktig-cpp skill`.

npm installs a prebuilt binary for Linux (glibc), macOS or Windows, on x64 or arm64; nothing is compiled.
The standard library and other headers that your code includes must be installed, as for compiling it.
The tool reads your project's `compile_commands.json`.

To use the MCP server, add this to your MCP client's configuration:

```json
{ "mcpServers": { "riktig-cpp": { "command": "npx", "args": ["-y", "riktig-cpp", "mcp"] } } }
```

See [the project](https://github.com/RiktigRefactor/RiktigRefactor.CPP#readme) for the refactorings and their options.
