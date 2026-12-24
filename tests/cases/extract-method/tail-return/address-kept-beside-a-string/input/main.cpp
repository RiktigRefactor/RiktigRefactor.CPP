#include <algorithm>
#include <string>
#include <vector>

int longest(std::string prefix) {
    std::vector<std::string> words{prefix, prefix + "ab", "x"};
    /*[*/int best = 0;
    for (const auto &word : words) {
        best = std::max(best, static_cast<int>(word.size()));
    }
    return best;/*]*/
}

int main() { return longest("hey") == 5 ? 0 : 1; }
