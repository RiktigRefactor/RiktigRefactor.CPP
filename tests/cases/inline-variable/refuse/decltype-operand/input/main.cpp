int main() {
    int /*|*/n = 4;
    decltype(n) other = 5;
    return n + other == 9 ? 0 : 1;
}
