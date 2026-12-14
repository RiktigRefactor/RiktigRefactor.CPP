int main() {
    volatile double a = 1.0 + 0x1p-27;
    volatile double b = 1.0 - 0x1p-27;
    volatile double c = -1.0;
    double x = a;
    double y = b;
    double z = c;
    double contractedLikeTheSelection = __extension__(x * y) + z;
    double result = __extension__(/*[*/x * y/*]*/) + z;
    return result == contractedLikeTheSelection ? 0 : 1;
}
