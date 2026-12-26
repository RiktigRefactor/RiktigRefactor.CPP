#include <cstddef>

#define PACK_TIGHTLY __pragma(pack(push, 1))
#define PACK_AS_BEFORE __pragma(pack(pop))

std::size_t packedSize = 0;

void measure() {
    PACK_TIGHTLY
    /*[*/struct Packed {
        char tag;
        int value;
    };
    packedSize = sizeof(Packed);/*]*/
    PACK_AS_BEFORE
}

int main() {
    measure();
    return packedSize == sizeof(char) + sizeof(int) ? 0 : 1;
}
