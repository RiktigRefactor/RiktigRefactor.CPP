int scaled(int value) {
    int /*|*/local = 3;
    return value * local;
}

int main() {
    return scaled(2) + scaled(5) == 21 ? 0 : 1;
}
