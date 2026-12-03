struct Base {
    virtual int scaled(int value, int /*|*/factor) {
        return value * factor;
    }
    virtual ~Base() = default;
};

struct Derived : Base {
    int scaled(int value, int factor) override {
        return value * factor + 1;
    }
};

int main() {
    Derived derived;
    Base& base = derived;
    return base.scaled(2, 3) + base.scaled(5, 3) == 23 ? 0 : 1;
}
