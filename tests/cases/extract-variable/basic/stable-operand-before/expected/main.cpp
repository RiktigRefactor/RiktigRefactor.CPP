int total(int price, int qty) {
    int base = price * qty;
    auto tax = base / 10;
    return base + tax;
}

int main() {
    return total(5, 20) == 110 ? 0 : 1;
}
