int main() {
    int value = 1;
    int unchanged = 0;
    /*[*/decltype(auto) copy = value;
    copy = 2;
    value += unchanged;/*]*/
    return value == 1 ? 0 : 1;
}
