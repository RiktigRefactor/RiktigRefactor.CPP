int seven() { return 3 + 4; }

int main() {
    int known = __builtin_constant_p(/*|*/seven());
    return known == 0 ? 0 : 1;
}
