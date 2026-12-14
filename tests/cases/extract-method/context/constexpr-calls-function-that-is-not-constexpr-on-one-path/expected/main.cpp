#include <type_traits>

int fallback() { return 7; }

static constexpr int positiveOrFallback(int x) {
    return x > 0 ? x : fallback();
}

constexpr int pick(int x) {
    int r = positiveOrFallback(x);
    return std::is_constant_evaluated() ? r : r + 100;
}

const int picked = pick(1);

int main() { return picked == 1 ? 0 : 1; }
