int offset(int value) {
    // The step is fixed.
    int /*|*/step = 4;
    return value + step;
}

int main() {
    return offset(1) == 5 ? 0 : 1;
}
