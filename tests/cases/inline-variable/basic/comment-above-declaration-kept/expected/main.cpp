int offset(int value) {
    // The step is fixed.
    return value + 4;
}

int main() {
    return offset(1) == 5 ? 0 : 1;
}
