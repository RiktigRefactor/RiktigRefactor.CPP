int fill() {
    int a[/*[*/3/*]*/] = {1, 2, 3};
    return a[0] + a[2];
}

int main() { return fill() == 4 ? 0 : 1; }
