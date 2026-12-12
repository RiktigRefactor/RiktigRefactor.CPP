int main() {
    int price = 4;
    int qty = 5;
    int total = 1;
    total += /*[*/price * qty/*]*/;
    return total == 21 ? 0 : 1;
}
