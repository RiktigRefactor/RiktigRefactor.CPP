#include <stddef.h>

int main() {
    size_t count = 3;
    auto bytes = /*[*/sizeof(double) * count/*]*/;
    return bytes == 24 ? 0 : 1;
}
