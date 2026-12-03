int scaled(int value, int factor) {
    return value * /*|*/factor;
}

int main() {
    return scaled(2, 3) + scaled(4, 3) == 18 ? 0 : 1;
}
