#include <vector>

int main() {
    std::vector<int> values(3);
    auto count = values.size();
    auto doubled = [](std::size_t count) { return count * 2; }(count);
    return doubled == 6 ? 0 : 1;
}
