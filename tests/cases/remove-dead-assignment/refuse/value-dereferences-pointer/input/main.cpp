int f(int *p) {
    int x = 0;
    /*|*/x = *p;
    return 2;
}

int main() {
    int v = 1;
    return f(&v) == 2 ? 0 : 1;
}
