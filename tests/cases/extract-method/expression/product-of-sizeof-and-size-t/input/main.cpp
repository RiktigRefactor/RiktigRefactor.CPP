#include <cstddef>

int main() {
    std::size_t count = 3;
    auto bytes = /*[*/sizeof(double) * count/*]*/;
    return bytes == 24 ? 0 : 1;
}
