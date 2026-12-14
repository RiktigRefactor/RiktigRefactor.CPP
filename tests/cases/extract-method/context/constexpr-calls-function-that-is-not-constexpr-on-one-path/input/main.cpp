#include <type_traits>

int fallback() { return 7; }

constexpr int pick(int x) {
    int r = /*[*/x > 0 ? x : fallback()/*]*/;
    return std::is_constant_evaluated() ? r : r + 100;
}

const int picked = pick(1);

int main() { return picked == 1 ? 0 : 1; }
