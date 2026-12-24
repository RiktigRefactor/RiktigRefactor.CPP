const double scale = 2.5;

constexpr int limit(int kind) {
    return kind == 0 ? 3 : /*[*/static_cast<int>(scale * 2)/*]*/;
}

extern int fixedLimit;
int seenByAnEarlierInitializer = fixedLimit;
int fixedLimit = limit(1);

int main() { return seenByAnEarlierInitializer == 5 && limit(0) == 3 ? 0 : 1; }
