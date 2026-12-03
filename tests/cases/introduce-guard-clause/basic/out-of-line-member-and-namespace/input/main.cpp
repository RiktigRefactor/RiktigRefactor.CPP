namespace shop {

struct Cart {
    int items = 0;
    void add(bool available);
};

void Cart::add(bool available) {
    items += 1;
    /*|*/if (available) {
        items += 10;
    }
}

} // namespace shop

int main() {
    shop::Cart cart;
    cart.add(true);
    cart.add(false);
    return cart.items == 12 ? 0 : 1;
}
