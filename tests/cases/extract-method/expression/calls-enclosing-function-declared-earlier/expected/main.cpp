int factorial(int n);

static int smaller(int n) {
    return factorial(n - 1);
}

int factorial(int n) {
    if (n <= 1) {
        return 1;
    }
    int rest = smaller(n);
    return n * rest;
}

int main() { return factorial(5) == 120 ? 0 : 1; }
