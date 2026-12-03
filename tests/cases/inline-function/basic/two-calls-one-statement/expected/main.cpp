int inc(int n) {
    return n + 1;
}

int main() {
    int x = 1;
    int n = x + 5;
    int r = inc(x) * 10 + (n + 1);
    return r == 27 ? 0 : 1;
}
