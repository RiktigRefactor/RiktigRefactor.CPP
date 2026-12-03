int shift(int value) {
    int /*|*/delta = -4;
    return value - delta;
}

int main() {
    return shift(10) == 14 ? 0 : 1;
}
