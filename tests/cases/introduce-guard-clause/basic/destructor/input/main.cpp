int total = 0;

struct Counter {
    int amount;
    bool live;

    ~Counter() {
        total += 1;
        /*|*/if (live) {
            total += amount;
        }
    }
};

int main() {
    {
        Counter first{10, true};
        Counter second{100, false};
    }
    return total == 12 ? 0 : 1;
}
