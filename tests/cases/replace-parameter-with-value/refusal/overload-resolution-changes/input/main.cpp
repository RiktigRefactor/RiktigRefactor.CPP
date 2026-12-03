int pick(int a, int /*|*/b) {
    return a + b;
}

int pick(long a) {
    return static_cast<int>(a) * 100;
}

int main() {
    return pick(1, 2) + pick(3, 2) + pick(1) == 200 + 3 + 5 - 100 ? 0 : 1;
}
