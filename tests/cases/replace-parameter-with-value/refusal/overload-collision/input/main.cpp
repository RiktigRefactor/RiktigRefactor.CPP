int pick(int a, int /*|*/b) {
    return a + b;
}

int pick(int a) {
    return a * 100;
}

int main() {
    return pick(1, 2) + pick(3, 2) + pick(1) == 108 ? 0 : 1;
}
