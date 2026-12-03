int sum(int a, int b) {
    return a + b;
}

int main() {
    int r = /*|*/sum(1, 2) * 3;
    return r == 9 ? 0 : 1;
}
