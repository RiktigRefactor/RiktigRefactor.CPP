#define SCALE 3

int scaledAndDoubled(int number) {
    int product = number * SCALE;
    return /*[*/product * 2/*]*/;
}

int main() { return scaledAndDoubled(5) == 30 ? 0 : 1; }
