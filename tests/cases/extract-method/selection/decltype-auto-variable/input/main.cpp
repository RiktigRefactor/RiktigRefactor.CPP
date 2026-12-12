int main() {
    int value = 1;
    decltype(auto) copy = /*[*/value/*]*/;
    copy = 2;
    return value == 1 ? 0 : 1;
}
