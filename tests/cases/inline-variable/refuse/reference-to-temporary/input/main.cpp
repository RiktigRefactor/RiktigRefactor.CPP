int larger(const int &a, const int &b) {
    return a > b ? a : b;
}

int main() {
    int base = 2;
    int /*|*/n = larger(base, 3);
    return n == 3 ? 0 : 1;
}
