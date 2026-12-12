#include <type_traits>

int main() {
    const int mode = /*[*/std::is_constant_evaluated() ? 1 : 2/*]*/;
    return mode == 1 ? 0 : 1;
}
