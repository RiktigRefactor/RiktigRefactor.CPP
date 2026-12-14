int main() {
    volatile double a = 1.0 + 0x1p-27;
    volatile double b = 1.0 - 0x1p-27;
    volatile double c = -1.0;
    double x = a;
    double y = b;
    double z = c;
    double contractedLikeTheSelection = _Generic(1, int: x * y, default: 0.0) + z;
    double result = /*[*/_Generic(1, int: x * y, default: 0.0)/*]*/ + z;
    return result == contractedLikeTheSelection ? 0 : 1;
}
