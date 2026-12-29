#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

std::size_t widest(std::vector<std::string> rows) {
    /*[*/// get the rows
    // and sort them/*]*/

    std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return a.size() < b.size(); });
    return rows.back().size();
}

int main() {
    return widest({"ab", "abcd", "a"}) == 4 ? 0 : 1;
}
