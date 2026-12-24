int /*keep:|*/factorial(int n) {
    return n <= 1 ? 1 : n * factorial(n - 1);
}

int /*|*/product_to(int n) {
    return n <= 1 ? 1 : n * product_to(n - 1);
}

int main() {
    return product_to(5) == 120 && factorial(4) == 24 ? 0 : 1;
}
