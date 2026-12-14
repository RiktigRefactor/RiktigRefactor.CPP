int main() {
    int a = 1;
    int r = 0;
    int &q = ++a;
    /*[*/q = 5;
    r = a;/*]*/
    return r == 5 ? 0 : 1;
}
