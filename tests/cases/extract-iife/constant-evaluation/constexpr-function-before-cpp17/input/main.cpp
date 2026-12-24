constexpr int scaled(int kind, int value) {
    return kind == 0 ? value : /*[*/value * 2/*]*/;
}

extern int fixedValue;
int valueSeenByAnEarlierInitializer = fixedValue;
int fixedValue = scaled(1, 2);

int main() { return valueSeenByAnEarlierInitializer == 4 && scaled(0, 2) == 2 ? 0 : 1; }
