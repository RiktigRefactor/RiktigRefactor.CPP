template <typename T>
T add_bonus(T v) { return v + /*[*/3/*]*/; }

int main() { return add_bonus(1) == 4 ? 0 : 1; }
