int main() {
    volatile double a = 1.0 + 0x1p-27;
    volatile double b = 1.0 - 0x1p-27;
    volatile double c = -1.0;
    double x = a;
    double y = b;
    double z = c;
    bool /*|*/chosen = true;
    double result = z + (chosen ? x * y : 0.0);
    bool notConstant = chosen;
    double roundedTwice = z + (notConstant ? x * y : 0.0);
    return result == roundedTwice ? 0 : 1;
}
