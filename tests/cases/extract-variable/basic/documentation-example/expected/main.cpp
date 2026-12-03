double totalCost(double price, int qty, double shipping) {
    // begin-snippet: extract-variable-after
    auto subtotal = price * qty;
    return subtotal + shipping;
    // end-snippet
}

int main() {
    return totalCost(2.5, 4, 1.0) == 11.0 ? 0 : 1;
}
