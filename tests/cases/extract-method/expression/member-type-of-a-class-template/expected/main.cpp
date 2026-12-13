#include <vector>

static std::size_t countOf(std::vector<int> &values) {
    return values.size();
}

int main() {
    std::vector<int> values(3);
    auto count = countOf(values);
    return count == 3 ? 0 : 1;
}
