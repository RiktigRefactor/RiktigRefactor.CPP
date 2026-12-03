int twiceSum(int a, int b) {
    int /*|*/sum = a + b;
    int doubled = sum * 2;
    return doubled;
}

int main() {
    return twiceSum(3, 4) == 14 ? 0 : 1;
}
