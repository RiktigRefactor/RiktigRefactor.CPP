#include <algorithm>
#include <string>
#include <vector>

static int extracted(std::vector<std::string> &words) {
    int best = 0;
    for (const auto &word : words) {
        best = std::max(best, static_cast<int>(word.size()));
    }
    return best;
}

int longest(std::string prefix) {
    std::vector<std::string> words{prefix, prefix + "ab", "x"};
    return extracted(words);
}

int main() { return longest("hey") == 5 ? 0 : 1; }
