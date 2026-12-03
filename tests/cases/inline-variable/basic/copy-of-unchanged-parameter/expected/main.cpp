int spread(int n) {
    return n * n + n;
}

int main() {
    return spread(3) == 12 ? 0 : 1;
}
