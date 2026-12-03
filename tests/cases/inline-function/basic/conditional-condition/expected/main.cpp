bool even(int n) {
    return n % 2 == 0;
}

int main() {
    int x = 4;
    int n = x;
    int r = (n % 2 == 0) ? 1 : 2;
    return r == 1 ? 0 : 1;
}
