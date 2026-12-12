static constexpr int squared(int a) {
    return a * a;
}

constexpr int hypotenuseSquared(int a, int b) {
    int first = squared(a);
    return first + b * b;
}

constexpr int fixed = hypotenuseSquared(3, 4);
static_assert(fixed == 25);

int main() { return hypotenuseSquared(6, 8) == 100 ? 0 : 1; }
