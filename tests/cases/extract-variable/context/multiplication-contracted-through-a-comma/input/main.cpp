int main() {
    volatile double a = 1.0 + 0x1p-27;
    volatile double b = 1.0 - 0x1p-27;
    volatile double c = -1.0;
    double x = a;
    double y = b;
    double z = c;
    double contractedLikeTheSelection = z + (0, x * y);
    double result = z + (0, /*[*/x * y/*]*/);
    return result == contractedLikeTheSelection ? 0 : 1;
}
