int main() {
    int /*|*/n = 4;
    int *pointer = &n;
    *pointer = 9;
    return n == 9 ? 0 : 1;
}
