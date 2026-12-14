int five() { return 5; }

int main() {
    const int count = /*|*/five();
    return __builtin_constant_p(count) ? 1 : 0;
}
