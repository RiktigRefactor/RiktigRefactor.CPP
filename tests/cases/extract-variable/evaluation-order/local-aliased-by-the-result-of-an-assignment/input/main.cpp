int main() {
    int a = 1;
    int *p = &(a += 0);
    int r = (*p = 5, /*[*/a + 0/*]*/);
    return r == 5 ? 0 : 1;
}
