long scale(long value) { return value * 1000; }

int twice(int value) {
    int result = /*[*/value * 2/*]*/;
    return result;
}

int main() { return twice(4) == 8 && scale(3) == 3000 ? 0 : 1; }
