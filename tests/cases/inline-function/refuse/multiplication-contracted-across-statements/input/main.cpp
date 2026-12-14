#pragma clang fp contract(fast)

static double product(double a, double b) { return a * b; }

static double multiplyAdd(double a, double b, double c) {
    double result = /*|*/product(a, b);
    return result + c;
}

int main() { return multiplyAdd(2, 3, 4) == 10 ? 0 : 1; }
