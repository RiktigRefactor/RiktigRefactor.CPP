int total(int price, int qty) {
    int base = price * qty;
    return base + /*[*/base / 10/*]*/;
}

int main() {
    return total(5, 20) == 110 ? 0 : 1;
}
