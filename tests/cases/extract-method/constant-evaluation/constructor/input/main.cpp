int measured() { return 7; }

struct Gauge {
    int limit = 0;

    constexpr explicit Gauge(int kind) {
        /*[*/if (kind == 0) {
            limit = 3;
        } else {
            limit = measured();
        }/*]*/
        ++limit;
    }
};

extern Gauge fixedGauge;
int seenByAnEarlierInitializer = fixedGauge.limit;
Gauge fixedGauge{0};

int main() { return seenByAnEarlierInitializer == 4 && Gauge{1}.limit == 8 ? 0 : 1; }
