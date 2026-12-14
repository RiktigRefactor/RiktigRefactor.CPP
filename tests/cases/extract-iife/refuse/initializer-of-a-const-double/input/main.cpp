int main() {
    const double length = /*[*/3.0 + 4.0/*]*/;
    char buffer[(int)length];
    return __builtin_object_size(buffer, 0) == 7 ? 0 : 1;
}
