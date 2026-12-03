struct Accumulator {
    int sum = 0;
    bool enabled = true;

    void add(int amount) {
        sum += 1;
        /*|*/if (enabled) {
            sum += amount;
        }
    }
};

int main() {
    Accumulator accumulator;
    accumulator.add(5);
    accumulator.enabled = false;
    accumulator.add(100);
    return accumulator.sum == 7 ? 0 : 1;
}
