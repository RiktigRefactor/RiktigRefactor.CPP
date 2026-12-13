int totalCost(int price, int qty, int shipping) {
    // begin-snippet: extract-variable-after
    auto subtotal = price * qty;
    return subtotal + shipping;
    // end-snippet
}

int main() {
    return totalCost(3, 4, 5) == 17 ? 0 : 1;
}
