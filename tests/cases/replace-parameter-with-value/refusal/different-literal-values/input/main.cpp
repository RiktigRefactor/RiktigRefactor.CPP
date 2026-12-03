int scaled(int value, int /*|*/factor) {
    return value * factor;
}

int main() {
    return scaled(2, 3) + scaled(5, 4) == 26 ? 0 : 1;
}
