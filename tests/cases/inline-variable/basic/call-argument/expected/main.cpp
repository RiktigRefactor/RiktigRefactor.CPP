int square(int value) {
    return value * value;
}

int squareOfSum(int a, int b) {
    return square(a + b);
}

int main() {
    return squareOfSum(2, 3) == 25 ? 0 : 1;
}
