int /*keep:|*/add(int a, int b = 1) {
    return a + b;
}

int /*|*/plus(int a, int b = 2) {
    return a + b;
}

int main() {
    return plus(1) == 3 && add(1) == 2 ? 0 : 1;
}
