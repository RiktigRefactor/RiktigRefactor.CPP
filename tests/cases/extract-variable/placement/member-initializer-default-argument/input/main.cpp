int add(int a, int b = /*[*/2 + 3/*]*/) {
    return a + b;
}

int main() {
    return add(1) == 6 ? 0 : 1;
}
