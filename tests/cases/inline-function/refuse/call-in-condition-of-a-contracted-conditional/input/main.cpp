bool chosen() { return true; }

int main() {
    volatile double a = 1.0 + 0x1p-27;
    volatile double b = 1.0 - 0x1p-27;
    volatile double c = -1.0;
    double x = a;
    double y = b;
    double z = c;
    double result = z + (/*|*/chosen() ? x * y : 0.0);
    double roundedTwice = z + (chosen() ? x * y : 0.0);
    return result == roundedTwice ? 0 : 1;
}
