#include <type_traits>

int result = 0;

int main() {
    const int base = 3;
    /*[*/const int value = base + (std::is_constant_evaluated() ? 0 : 100);
    result = value;/*]*/
    return result == 3 ? 0 : 1;
}
