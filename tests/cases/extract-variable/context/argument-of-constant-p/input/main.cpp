int main() {
    int known = __builtin_constant_p(/*[*/3 + 4/*]*/);
    return known == 1 ? 0 : 1;
}
