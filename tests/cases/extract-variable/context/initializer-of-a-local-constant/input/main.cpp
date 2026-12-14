#include <type_traits>

int main() {
    const int base = 3;
    const int value = base + /*[*/(std::is_constant_evaluated() ? 0 : 100)/*]*/;
    return value == 3 ? 0 : 1;
}
