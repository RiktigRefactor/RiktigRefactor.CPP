#define CHECKED(value) ((value) < 0 ? 0 : (value))

int positive(int value) { return CHECKED(value); }

int twice(int value) {
    int result = /*[*/value * 2/*]*/;
    return result;
}

int main() { return twice(4) == 8 && positive(-3) == 0 ? 0 : 1; }
