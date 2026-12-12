int main() {
    int count = 5;
    int before = /*[*/count++/*]*/;
    return before == 5 && count == 6 ? 0 : 1;
}
