int main() {
    enum { Scale = 3 };
    int value = 4;
    int result = /*[*/value * Scale/*]*/;
    return result == 12 ? 0 : 1;
}
