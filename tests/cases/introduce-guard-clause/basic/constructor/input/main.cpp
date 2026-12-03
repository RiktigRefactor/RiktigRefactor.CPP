struct Widget {
    int value = 0;

    explicit Widget(int amount) {
        value = 1;
        /*|*/if (amount > 0) {
            value += amount;
            value *= 2;
        }
    }
};

int main() {
    Widget positive(4);
    Widget negative(-4);
    return positive.value == 10 && negative.value == 1 ? 0 : 1;
}
