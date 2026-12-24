int measured() { return 7; }

static constexpr int extracted(int kind) {
    return kind == 0 ? 3 : measured();
}

constexpr int limit(int kind) {
    return extracted(kind);
}

extern int fixedLimit;
int limitSeenByAnEarlierInitializer = fixedLimit;
int fixedLimit = limit(0);

int main() { return limitSeenByAnEarlierInitializer == 3 && limit(1) == 7 ? 0 : 1; }
