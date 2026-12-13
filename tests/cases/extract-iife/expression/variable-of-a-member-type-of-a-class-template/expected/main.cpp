#include <vector>

int main() {
    std::vector<int> values(3);
    auto count = values.size();
    auto doubled = [](std::vector<int>::size_type count) { return count * 2; }(count);
    return doubled == 6 ? 0 : 1;
}
