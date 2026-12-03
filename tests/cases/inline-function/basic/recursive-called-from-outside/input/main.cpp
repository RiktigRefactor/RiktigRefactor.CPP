int fact(int n) {
    return n <= 1 ? 1 : n * fact(n - 1);
}

int main() {
    int r = /*|*/fact(4);
    return r == 24 ? 0 : 1;
}
