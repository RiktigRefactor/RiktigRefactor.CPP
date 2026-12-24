#include <algorithm>
#include <string>
#include <vector>

int longest(std::string prefix) {
    std::vector<std::string> words{prefix, prefix + "ab", "x"};
    return [](std::vector<std::string> &words) -> int {
        int best = 0;
        for (const auto &word : words) {
            best = std::max(best, static_cast<int>(word.size()));
        }
        return best;
    }(words);
}

int main() { return longest("hey") == 5 ? 0 : 1; }
