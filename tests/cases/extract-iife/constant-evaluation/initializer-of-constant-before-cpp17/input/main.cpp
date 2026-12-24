template <typename T>
constexpr bool isArrayOfFour(T &) {
    return false;
}
constexpr bool isArrayOfFour(int (&)[4]) { return true; }

int main() {
    const int size = /*[*/2 * 2/*]*/;
    int items[size] = {};
    return isArrayOfFour(items) ? 0 : 1;
}
