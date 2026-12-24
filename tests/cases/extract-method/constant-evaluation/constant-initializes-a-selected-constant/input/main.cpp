#include <type_traits>

int read() {
    const int base = 5;
    int result = 0;
    /*[*/const int limit = base + (std::is_constant_evaluated() ? 1 : 2);
    result = limit;/*]*/
    return result;
}

int main() { return read() == 6 ? 0 : 1; }
