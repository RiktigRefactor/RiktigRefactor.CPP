int shifted(int value, int /*|*/delta) {
    return value + delta;
}

int main() {
    return shifted(10, -3) + shifted(1, -3) == 5 ? 0 : 1;
}
