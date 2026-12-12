struct Tally {
    int total = 0;
private:
    constexpr void addToTotal(int value) {
        total += value;
    }

public:
    void addAll(const int *values, int count) {
        auto add = [this](int value) {
            addToTotal(value);
        };
        for (int i = 0; i < count; ++i) {
            add(values[i]);
        }
    }
};

int main() {
    Tally tally;
    int values[3] = {1, 2, 3};
    tally.addAll(values, 3);
    return tally.total == 6 ? 0 : 1;
}
