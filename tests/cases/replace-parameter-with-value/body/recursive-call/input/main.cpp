int sumDown(int n, int /*|*/step) {
    if (n <= 0) {
        return 0;
    }
    return n + sumDown(n - step, 1);
}

int main() {
    return sumDown(4, 1) == 10 ? 0 : 1;
}
