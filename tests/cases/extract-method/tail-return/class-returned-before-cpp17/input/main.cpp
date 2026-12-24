struct Money {
    int cents;
    int copies = 0;
    explicit Money(int value) : cents(value) {}
    Money(const Money &other) : cents(other.cents), copies(other.copies + 1) {}
};

Money price(int quantity) {
    /*[*/int cents = quantity * 5;
    return Money(cents);/*]*/
}

int main() { return price(3).cents == 15 ? 0 : 1; }
