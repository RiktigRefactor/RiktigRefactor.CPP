int measured() { return 7; }

static constexpr int extracted(int kind) {
    return kind == 0 ? 3 : measured();
}

constexpr int limit(int kind) {
    auto chosen = [](int kind) {
        int result = extracted(kind);
        return result + 1;
    };
    return chosen(kind);
}

extern int fixedLimit;
int seenByAnEarlierInitializer = fixedLimit;
int fixedLimit = limit(0);

int main() { return seenByAnEarlierInitializer == 4 && limit(1) == 8 ? 0 : 1; }
