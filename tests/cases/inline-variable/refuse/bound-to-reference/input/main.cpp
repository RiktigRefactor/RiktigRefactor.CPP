int main() {
    int /*|*/n = 1;
    int &alias = n;
    alias = 3;
    return n == 3 ? 0 : 1;
}
