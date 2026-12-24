#include <array>

int read() {
    constexpr int length = 3;
    /*[*/std::array<int, length> values{1, 2, 3};
    return values[length - 1];/*]*/
}

int main() { return read() == 3 ? 0 : 1; }
