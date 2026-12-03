int main() {
    volatile int /*|*/n = 3;
    return n == 3 ? 0 : 1;
}
