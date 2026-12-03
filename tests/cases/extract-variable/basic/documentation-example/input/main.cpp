double totalCost(double price, int qty, double shipping) {
    // begin-snippet: extract-variable-before
    return /*[*/price * qty/*]*/ + shipping;
    // end-snippet
}

int main() {
    return totalCost(2.5, 4, 1.0) == 11.0 ? 0 : 1;
}
