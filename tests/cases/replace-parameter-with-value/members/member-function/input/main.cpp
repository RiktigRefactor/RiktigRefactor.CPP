struct Counter {
    int total = 0;
    void add(int amount, int /*|*/times) {
        total += amount * times;
    }
};

int main() {
    Counter counter;
    counter.add(2, 3);
    Counter* pointer = &counter;
    pointer->add(4, 3);
    return counter.total == 18 ? 0 : 1;
}
