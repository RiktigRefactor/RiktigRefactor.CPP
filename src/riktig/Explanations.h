#pragma once

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/JSON.h"

#include <optional>
#include <string>
#include <vector>

namespace riktig {

// The longer guidance on a refusal or warning code, read from refusal-codes.md, the repo's one list of the codes.
struct Explanation {
    std::string code;
    std::string meaning;
    std::vector<std::string> nextSteps; // most useful first

    [[nodiscard]] llvm::json::Value toJson() const;
    [[nodiscard]] std::string render() const;
};

std::optional<Explanation> explainCode(llvm::StringRef code);
std::vector<std::string> explainableCodes();
std::string unknownCodeMessage(llvm::StringRef code);

} // namespace riktig
