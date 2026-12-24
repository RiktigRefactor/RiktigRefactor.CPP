#pragma once

#include <string>

namespace riktig {

// Serves the Model Context Protocol on stdin and stdout until stdin ends (see the specification's
// library-cli-mcp-and-editor-interfaces.md#mcp). Nothing but protocol messages reaches stdout.
void serveMcp(const std::string &toolVersion);

} // namespace riktig
