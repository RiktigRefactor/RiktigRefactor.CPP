int factorial(int n);

int factorial(int n) {
    if (n <= 1) {
        return 1;
    }
    int rest = /*[*/factorial(n - 1)/*]*/;
    return n * rest;
}

int main() { return factorial(5) == 120 ? 0 : 1; }
