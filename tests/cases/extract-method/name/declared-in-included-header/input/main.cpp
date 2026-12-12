#include <cstdlib>

int half(int value) {
    int result = /*[*/value / 2/*]*/;
    return result;
}

int main() { return half(10) == 5 && std::abs(-1) == 1 ? 0 : 1; }
