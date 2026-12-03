int main() {
    const int /*|*/n = 4;
#ifdef OTHER
    return n;
#endif
    return n == 4 ? 0 : 1;
}
