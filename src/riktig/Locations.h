#pragma once

#include "Protocol.h"

#include "llvm/ADT/StringRef.h"

#include <optional>
#include <string>

namespace riktig {

// What the location of a refactoring is: one point, or a stretch of code.
enum class LocationKind { Cursor, Range };

// A location as a request gives it.
struct RequestedLocation {
    std::string file;
    std::optional<Position> start;
    std::optional<Position> end;
    std::optional<std::string> selectionPattern;
};

struct FoundLocation {
    Position start;
    Position end; // of a cursor, the same as `start`
};

// Checks `selectionPattern` against the location, or finds the location by it when no position is given (see the
// specification's request-and-result-protocol.md#checking-the-location). Returns why it refuses, or fills `found`.
std::optional<RefusalReason> findLocation(const RequestedLocation &requested, LocationKind kind, llvm::StringRef text,
                                          llvm::StringRef displayPath, FoundLocation &found);

} // namespace riktig
