#include <stddef.h>

static auto bytesFor(size_t count) {
    return sizeof(double) * count;
}

int main() {
    size_t count = 3;
    auto bytes = bytesFor(count);
    return bytes == 24 ? 0 : 1;
}
