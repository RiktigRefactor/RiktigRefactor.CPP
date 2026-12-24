#include <array>

int total() {
    constexpr int length = 3;
    std::array<int, length> values{1, 2, 3};
    int result = [](std::array<int, length> &values) { return values[0] + values[1] + values[2]; }(values);
    return result;
}

int main() { return total() == 6 ? 0 : 1; }
