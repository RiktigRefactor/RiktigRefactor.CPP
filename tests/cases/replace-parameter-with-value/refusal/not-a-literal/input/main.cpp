int scaled(int value, int /*|*/factor) {
    return value * factor;
}

int main() {
    int three = 3;
    return scaled(2, 3) + scaled(5, three) == 21 ? 0 : 1;
}
