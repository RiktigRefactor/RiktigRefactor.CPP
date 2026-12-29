#include <algorithm>
#include <cassert>
#include <cstddef>
#include <string>
#include <vector>

std::size_t widest(std::vector<std::string> rows) {
    std::ranges::sort(rows, {}, &std::string::size);
    // begin-snippet: remove-comment-after
    return rows.back().size();
    // end-snippet
}

int main() {
    assert(widest({"ab", "abcd", "a"}) == 4);
    return 0;
}
