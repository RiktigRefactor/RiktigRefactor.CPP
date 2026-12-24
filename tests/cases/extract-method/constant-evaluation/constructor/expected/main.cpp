int measured() { return 7; }

struct Gauge {
    int limit = 0;

private:
    constexpr void extracted(int kind) {
        if (kind == 0) {
            limit = 3;
        } else {
            limit = measured();
        }
    }

public:
    constexpr explicit Gauge(int kind) {
        extracted(kind);
        ++limit;
    }
};

extern Gauge fixedGauge;
int seenByAnEarlierInitializer = fixedGauge.limit;
Gauge fixedGauge{0};

int main() { return seenByAnEarlierInitializer == 4 && Gauge{1}.limit == 8 ? 0 : 1; }
