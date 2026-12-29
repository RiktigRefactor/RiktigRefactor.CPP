#include <algorithm>
#include <cassert>
#include <cstddef>
#include <string>
#include <vector>

std::size_t widest(std::vector<std::string> rows) {
    // begin-snippet: change-comment-after
    // Rows of the same size can come in any order.
    std::ranges::sort(rows, {}, &std::string::size);
    // end-snippet
    return rows.back().size();
}

int main() {
    assert(widest({"ab", "abcd", "a"}) == 4);
    return 0;
}
