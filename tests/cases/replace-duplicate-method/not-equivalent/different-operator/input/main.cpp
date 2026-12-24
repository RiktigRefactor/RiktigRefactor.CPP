int /*keep:|*/combine(int a, int b) {
    return a + b;
}

int /*|*/scale(int a, int b) {
    return a * b;
}

int main() {
    return scale(2, 3) == 6 && combine(2, 3) == 5 ? 0 : 1;
}
