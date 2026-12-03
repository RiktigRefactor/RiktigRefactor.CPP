int spread(int n) {
    int /*|*/base = n;
    return base * base + base;
}

int main() {
    return spread(3) == 12 ? 0 : 1;
}
