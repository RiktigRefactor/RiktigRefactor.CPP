class Counter {
    static int base() {
        return 40;
    }

public:
    static int next(int n) {
        return base() + n;
    }
};

int main() {
    int r = Counter::/*|*/next(2);
    return r == 42 ? 0 : 1;
}
