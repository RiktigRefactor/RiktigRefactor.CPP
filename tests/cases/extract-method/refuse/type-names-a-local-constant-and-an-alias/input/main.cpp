#include <array>
#include <cstddef>

std::size_t total() {
    constexpr int length = 3;
    std::array<std::size_t, length> values{1, 2, 3};
    auto result = /*[*/values.front()/*]*/;
    return result + values[1] + values[2];
}

int main() { return total() == 6 ? 0 : 1; }
