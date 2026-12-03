int sumDown(int n) {
    int step = 1;
    if (n <= 0) {
        return 0;
    }
    return n + sumDown(n - step);
}

int main() {
    return sumDown(4) == 10 ? 0 : 1;
}
