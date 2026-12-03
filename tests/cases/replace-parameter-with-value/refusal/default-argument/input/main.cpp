int scaled(int value, int /*|*/factor = 3) {
    return value * factor;
}

int main() {
    return scaled(2, 3) + scaled(5, 3) == 21 ? 0 : 1;
}
