int main() {
    int a = 0;
    int r = 0;
    int *p = &(a = 1);
    [](int *p, int &r, int &a) {
        *p = 5;
        r = a;
    }(p, r, a);
    return r == 5 ? 0 : 1;
}
