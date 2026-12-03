struct Pair {
    int a;
    int b;
};

int sum(int base, Pair /*|*/pair) {
    return base + pair.a + pair.b;
}

int main() {
    return sum(1, Pair{1, 2}) + sum(2, Pair{1, 2}) == 9 ? 0 : 1;
}
