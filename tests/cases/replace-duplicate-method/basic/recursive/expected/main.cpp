int factorial(int n) {
    return n <= 1 ? 1 : n * factorial(n - 1);
}

int main() {
    return factorial(5) == 120 && factorial(4) == 24 ? 0 : 1;
}
