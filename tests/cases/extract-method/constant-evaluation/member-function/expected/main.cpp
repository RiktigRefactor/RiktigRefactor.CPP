int measured() { return 7; }

struct Gauge {
    int base;

private:
    constexpr int extracted(int kind) const {
        return kind == 0 ? base : measured();
    }

public:
    constexpr int limit(int kind) const {
        return extracted(kind);
    }
};

extern int fixedLimit;
int seenByAnEarlierInitializer = fixedLimit;
int fixedLimit = Gauge{3}.limit(0);

int main() { return seenByAnEarlierInitializer == 3 && Gauge{3}.limit(1) == 7 ? 0 : 1; }
