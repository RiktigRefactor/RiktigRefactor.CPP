static int sum(int a, int b) {
    return (a + b);
}

int add(int a, int b) {
    return sum(a, b);
}

int main() { return add(1, 2) == 3 ? 0 : 1; }
