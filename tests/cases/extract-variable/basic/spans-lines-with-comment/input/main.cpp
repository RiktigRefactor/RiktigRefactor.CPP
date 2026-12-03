int total(int price, int qty, int shipping) {
    return /*[*/price * qty // before shipping
        + 1/*]*/ + shipping;
}

int main() {
    return total(3, 4, 5) == 18 ? 0 : 1;
}
