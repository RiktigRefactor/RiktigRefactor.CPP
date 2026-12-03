int f(int a, int b) {
    int scratch = 0;
    /*|*/scratch =
        (a > b && b > 0)
            ? 1
            : 2;
    return a + b;
}

int main() {
    return f(2, 1) == 3 ? 0 : 1;
}
