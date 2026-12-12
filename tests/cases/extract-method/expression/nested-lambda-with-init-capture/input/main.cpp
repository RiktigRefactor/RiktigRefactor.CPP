int main() {
    int offset = 40;
    int value = /*[*/[copy = offset](int extra) { return copy + extra; }(2)/*]*/;
    return value == 42 ? 0 : 1;
}
