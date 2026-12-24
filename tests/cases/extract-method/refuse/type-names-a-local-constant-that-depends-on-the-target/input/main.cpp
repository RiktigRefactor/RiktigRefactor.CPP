#include <array>

int total() {
    constexpr int length = sizeof(long);
    std::array<int, length> values{1, 2, 3};
    int result = /*[*/values[0] + values[1] + values[2]/*]*/;
    return result;
}

int main() { return total() == 6 ? 0 : 1; }
