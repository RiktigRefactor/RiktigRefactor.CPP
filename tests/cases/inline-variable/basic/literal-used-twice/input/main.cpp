int scaled(int value) {
    const int factor = 3;
    return value * /*|*/factor + factor;
}

int main() {
    return scaled(2) == 9 ? 0 : 1;
}
