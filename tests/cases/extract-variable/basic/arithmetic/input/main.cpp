int totalCost(int price, int qty, int shipping) {
    return /*[*/price * qty/*]*/ + shipping;
}

int main() {
    return totalCost(3, 4, 5) == 17 ? 0 : 1;
}
