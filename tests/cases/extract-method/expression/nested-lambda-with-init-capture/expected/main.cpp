static int addOffset(int offset) {
    return [copy = offset](int extra) { return copy + extra; }(2);
}

int main() {
    int offset = 40;
    int value = addOffset(offset);
    return value == 42 ? 0 : 1;
}
