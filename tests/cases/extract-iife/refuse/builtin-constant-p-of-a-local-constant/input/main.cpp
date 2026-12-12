int main() {
    const int size = 8;
    int known = /*[*/__builtin_constant_p(size)/*]*/;
    return known == 1 ? 0 : 1;
}
