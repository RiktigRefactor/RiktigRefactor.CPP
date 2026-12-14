#include <type_traits>

int main() {
    constexpr int side = 3;
    int next = /*[*/std::integral_constant<int, side>::value + 1/*]*/;
    return next == 4 ? 0 : 1;
}
