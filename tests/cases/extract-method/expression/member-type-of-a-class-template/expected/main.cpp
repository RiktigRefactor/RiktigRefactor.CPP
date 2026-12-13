#include <vector>

static std::vector<int>::size_type countOf(std::vector<int> &values) {
    return values.size();
}

int main() {
    std::vector<int> values(3);
    auto count = countOf(values);
    return count == 3 ? 0 : 1;
}
