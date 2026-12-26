double multiply(double first, double second) { return first * second; }

int main() {
    volatile double a = 1.0 + 0x1p-27;
    volatile double b = 1.0 - 0x1p-27;
    volatile double c = -1.0;
    double x = a;
    double y = b;
    double z = c;
    double result = double{/*|*/multiply(x, y)} + z;
    double roundedTwice = (x * y);
    roundedTwice = roundedTwice + z;
    return result == roundedTwice ? 0 : 1;
}
