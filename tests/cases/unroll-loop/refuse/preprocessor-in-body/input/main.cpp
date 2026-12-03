int main() {
    int count = 0;
    /*|*/for (int i = 0; i < 2; ++i) {
#if 1
        count += 1;
#endif
    }
    return count == 2 ? 0 : 1;
}
