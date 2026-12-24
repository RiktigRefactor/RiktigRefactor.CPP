consteval int squared(int value) { return value * value; }

int main() {
    constexpr int area = [](int side) { return /*[*/squared(side) + 1/*]*/; }(3);
    return area == 10 ? 0 : 1;
}
