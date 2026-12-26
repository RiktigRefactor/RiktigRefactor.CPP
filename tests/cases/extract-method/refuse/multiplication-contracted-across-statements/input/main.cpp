#pragma clang fp contract(fast)

static double multiplyAdd(double a, double b, double c) {
    double product = 0;
    /*[*/product = a * b;/*]*/
    return product + c;
}

int main() { return multiplyAdd(2, 3, 4) == 10 ? 0 : 1; }
