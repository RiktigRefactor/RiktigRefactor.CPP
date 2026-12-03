int scaled(int value, int /*|*/factor) {
    return value * factor;
}

int main() {
    int (*pointer)(int, int) = &scaled;
    return scaled(2, 3) + pointer(5, 3) == 21 ? 0 : 1;
}
