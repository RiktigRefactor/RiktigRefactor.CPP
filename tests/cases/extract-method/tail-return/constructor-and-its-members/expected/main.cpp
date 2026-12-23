struct Range {
    int low = 0;
    int high = 0;
private:
    void extracted(int to, int from) {
        if (to < from) {
            high = from;
            return;
        }
        high = to;
    }

public:
    Range(int from, int to) {
        low = from;
        extracted(to, from);
    }
};

int main() {
    Range empty(5, 1);
    Range full(1, 5);
    return empty.high == 5 && full.high == 5 && full.low == 1 ? 0 : 1;
}
