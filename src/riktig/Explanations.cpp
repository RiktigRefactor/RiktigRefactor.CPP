#include "Explanations.h"

#include "RefusalCodesDocument.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringExtras.h"

namespace riktig {

namespace {

// Each row of a table of codes: the code, its meaning, and next steps separated by `<br>`. A code that is both a
// refusal and a warning has a row in each table.
std::vector<Explanation> readExplanations() {
    std::vector<Explanation> explanations;
    llvm::StringRef rest(reinterpret_cast<const char *>(refusalCodesDocument), sizeof(refusalCodesDocument));
    while (!rest.empty()) {
        auto [line, remainder] = rest.split('\n');
        rest = remainder;
        line = line.rtrim();
        if (!line.consume_front("| `") || !line.consume_back(" |")) {
            continue;
        }
        auto [code, cells] = line.split("` | ");
        size_t lastSeparator = cells.rfind(" | ");
        if (lastSeparator == llvm::StringRef::npos) {
            continue;
        }
        llvm::SmallVector<llvm::StringRef> steps;
        cells.substr(lastSeparator + 3).split(steps, "<br>");
        auto earlier = llvm::find_if(explanations, [&](const Explanation &known) { return known.code == code.str(); });
        if (earlier == explanations.end()) {
            explanations.push_back(
                {.code = code.str(), .meaning = cells.take_front(lastSeparator).str(), .nextSteps = {}});
            earlier = explanations.end() - 1;
        } else {
            earlier->meaning += " As a warning: " + cells.take_front(lastSeparator).str();
        }
        for (auto step : steps) {
            if (!llvm::is_contained(earlier->nextSteps, step.str())) {
                earlier->nextSteps.push_back(step.str());
            }
        }
    }
    return explanations;
}

const std::vector<Explanation> &allExplanations() {
    static const std::vector<Explanation> explanations = readExplanations();
    return explanations;
}

} // namespace

llvm::json::Value Explanation::toJson() const {
    llvm::json::Array steps;
    for (const auto &step : nextSteps) {
        steps.push_back(step);
    }
    return llvm::json::Object{
        {.K = "code", .V = code},
        {.K = "meaning", .V = meaning},
        {.K = "nextSteps", .V = std::move(steps)},
    };
}

std::string Explanation::render() const {
    std::string text = code + "\n\n" + meaning + "\n\nNext steps:\n";
    for (const auto &step : nextSteps) {
        text += "- " + step + "\n";
    }
    return text;
}

std::optional<Explanation> explainCode(llvm::StringRef code) {
    for (const auto &explanation : allExplanations()) {
        if (explanation.code == code) {
            return explanation;
        }
    }
    return std::nullopt;
}

std::vector<std::string> explainableCodes() {
    std::vector<std::string> codes;
    for (const auto &explanation : allExplanations()) {
        codes.push_back(explanation.code);
    }
    return codes;
}

std::string unknownCodeMessage(llvm::StringRef code) {
    return "There is no code `" + code.str() + "`. The codes are: " + llvm::join(explainableCodes(), ", ") + ".";
}

} // namespace riktig
