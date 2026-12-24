struct Money {
    int cents;
    constexpr Money(int units) : cents(units * 100) {}
};

struct Limits {};

struct Shop {
    static constexpr Money /*|*/minimum = 40;
};

int main() { return Shop::minimum.cents == 4000 ? 0 : 1; }
