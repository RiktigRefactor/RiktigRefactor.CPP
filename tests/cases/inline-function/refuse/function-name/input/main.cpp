#include <cstddef>

std::size_t name_size(int n) {
    return sizeof(__func__);
}

int main() {
    std::size_t r = /*|*/name_size(1);
    return r == sizeof("name_size") ? 0 : 1;
}
