#ifdef LEGACY_BUILD
int legacyTotal(int a, int b) { return a - b; }
int total(int a, int b) { return legacyTotal(a, b); }
#endif

int sum(int a, int b) {
    int result = /*[*/a + b/*]*/;
    return result;
}

int main() { return sum(2, 3) == 5 ? 0 : 1; }
