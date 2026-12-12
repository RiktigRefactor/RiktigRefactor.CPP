struct Counter {
    int count = 0;
    void bump() { ++count; }
private:
    void bumpTwice() {
        bump();
        bump();
    }

public:
    void twice() {
        bumpTwice();
    }
};

int main() {
    Counter counter;
    counter.twice();
    return counter.count == 2 ? 0 : 1;
}
