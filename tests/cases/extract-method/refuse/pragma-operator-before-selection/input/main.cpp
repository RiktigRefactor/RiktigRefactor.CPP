#include <cstddef>

std::size_t packedSize = 0;

void measure() {
    _Pragma("pack(push, 1)")
    /*[*/struct Packed {
        char tag;
        int value;
    };
    packedSize = sizeof(Packed);/*]*/
    _Pragma("pack(pop)")
}

int main() {
    measure();
    return packedSize == sizeof(char) + sizeof(int) ? 0 : 1;
}
