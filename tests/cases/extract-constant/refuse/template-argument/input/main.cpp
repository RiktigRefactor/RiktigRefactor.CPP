template <int N> struct Tag { static constexpr int value = N; };

int get() { return Tag</*[*/5/*]*/>::value; }

int main() { return get() == 5 ? 0 : 1; }
