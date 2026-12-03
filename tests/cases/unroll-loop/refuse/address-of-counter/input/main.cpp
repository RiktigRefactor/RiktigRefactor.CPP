int main() {
    int total = 0;
    /*|*/for (int i = 0; i < 2; ++i) {
        int *p = &i;
        total += *p;
    }
    return total == 1 ? 0 : 1;
}
