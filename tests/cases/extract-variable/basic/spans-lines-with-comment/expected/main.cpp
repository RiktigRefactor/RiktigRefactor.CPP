int total(int price, int qty, int shipping) {
    auto subtotal = price * qty // before shipping
        + 1;
    return subtotal + shipping;
}

int main() {
    return total(3, 4, 5) == 18 ? 0 : 1;
}
