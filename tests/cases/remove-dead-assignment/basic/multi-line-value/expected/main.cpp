int f(int a, int b) {
    int scratch = 0;
    return a + b;
}

int main() {
    return f(2, 1) == 3 ? 0 : 1;
}
