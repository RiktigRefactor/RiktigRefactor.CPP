double scale(double left, double right) {
    return left * right;
}

int main() {
    volatile double a = 1.0 + 0x1p-27;
    volatile double b = 1.0 - 0x1p-27;
    volatile double c = -1.0;
    double x = a;
    double y = b;
    double z = c;
    double product = x * y;
    double roundedTwice = product + z;
    double result = /*|*/scale(x, y) + z;
    return result == roundedTwice ? 0 : 1;
}
