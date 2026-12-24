int /*|*/total(int price, int quantity) {
#ifdef DOUBLE
    price = price * 2;
#endif
    return price * quantity;
}

int main() { return total(3, 4) == 12 ? 0 : 1; }
