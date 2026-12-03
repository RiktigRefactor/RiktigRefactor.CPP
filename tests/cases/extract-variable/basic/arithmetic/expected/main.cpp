int totalCost(int price, int qty, int shipping) {
    auto subtotal = price * qty;
    return subtotal + shipping;
}

int main() {
    return totalCost(3, 4, 5) == 17 ? 0 : 1;
}
