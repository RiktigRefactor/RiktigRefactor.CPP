int square(int value) {
    return value * value;
}

int squareOfSum(int a, int b) {
    int /*|*/sum = a + b;
    return square(sum);
}

int main() {
    return squareOfSum(2, 3) == 25 ? 0 : 1;
}
