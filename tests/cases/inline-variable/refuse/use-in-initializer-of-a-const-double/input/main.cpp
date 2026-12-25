int main() {
    double /*|*/sum = 3.0 + 4.0;
    const double length = sum;
    char buffer[(int)length];
    return __builtin_object_size(buffer, 0) == static_cast<decltype(sizeof(0))>(-1) ? 0 : 1;
}
