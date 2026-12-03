int inc(int n) {
    return n + 1;
}

int main() {
    int x = 1;
    int r = inc(x) * 10 + /*|*/inc(x + 5);
    return r == 27 ? 0 : 1;
}
