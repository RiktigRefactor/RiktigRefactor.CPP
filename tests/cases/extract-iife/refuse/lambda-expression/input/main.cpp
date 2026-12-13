int main() {
    int base = 3;
    auto doubled = /*[*/[sum = base + 1] { return sum * 2; }/*]*/;
    return doubled() == 8 ? 0 : 1;
}
