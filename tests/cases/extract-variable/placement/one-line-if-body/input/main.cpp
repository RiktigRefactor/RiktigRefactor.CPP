int pick(bool c, int a, int b) {
    if (c) return /*[*/a + b/*]*/;
    return 0;
}

int main() {
    return pick(true, 1, 2) == 3 && pick(false, 1, 2) == 0 ? 0 : 1;
}
