#include <array>

static std::array<int, 3UL>::value_type sum(std::array<int, 3> &values) {
    return values[0] + values[1] + values[2];
}

int total() {
    constexpr int length = 3;
    std::array<int, length> values{1, 2, 3};
    int result = sum(values);
    return result;
}

int main() { return total() == 6 ? 0 : 1; }
