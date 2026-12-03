int shift(int value) {
    return value - (-4);
}

int main() {
    return shift(10) == 14 ? 0 : 1;
}
