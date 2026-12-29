#include <cstddef>

int main() { return sizeof(std::size_t) > 1 ? 0 : 1; }
