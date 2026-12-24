#include <ranges>

struct Digits {
    int values[3] = {1, 2, 3};
    const int * /*|*/first() const { return values; }
    const int *end() const { return values + 3; }
};

int main() { return !std::ranges::range<const Digits> ? 0 : 1; }
