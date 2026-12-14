int main() {
    int a = 0;
    int r = 0;
    int *p = &(a = 1);
    /*[*/*p = 5;
    r = a;/*]*/
    return r == 5 ? 0 : 1;
}
