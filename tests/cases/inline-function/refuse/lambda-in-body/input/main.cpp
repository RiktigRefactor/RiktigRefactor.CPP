int apply(int n) {
    return [](int k) { return k + 1; }(n);
}

int main() {
    int r = /*|*/apply(1);
    return r == 2 ? 0 : 1;
}
