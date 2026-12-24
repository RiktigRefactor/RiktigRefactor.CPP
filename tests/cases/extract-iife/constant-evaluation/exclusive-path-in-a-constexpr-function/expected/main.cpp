int measured() { return 7; }

constexpr int limit(int kind) {
    int result = 0;
    [](int kind, int &result) {
        if (kind == 0) {
            result = 3;
        } else {
            result = measured();
        }
    }(kind, result);
    return result + 1;
}

extern int fixedLimit;
int seenByAnEarlierInitializer = fixedLimit;
int fixedLimit = limit(0);

int main() { return seenByAnEarlierInitializer == 4 && limit(1) == 8 ? 0 : 1; }
