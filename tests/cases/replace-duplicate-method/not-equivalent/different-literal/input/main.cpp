int /*keep:|*/plusOne(int x) {
    return x + 1;
}

int /*|*/plusTwo(int x) {
    return x + 2;
}

int main() {
    return plusTwo(1) == 3 && plusOne(1) == 2 ? 0 : 1;
}
