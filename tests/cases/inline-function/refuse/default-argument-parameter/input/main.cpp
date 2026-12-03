int add(int a, int b = 10) {
    return a + b;
}

int main() {
    int r = /*|*/add(1);
    return r == 11 ? 0 : 1;
}
