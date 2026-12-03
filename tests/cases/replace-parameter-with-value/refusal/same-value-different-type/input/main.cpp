int run(int a, int /*|*/z) {
    return a + z;
}

int main() {
    return run(1, 2) + run(1, 2.0) == 6 ? 0 : 1;
}
