int scaled(int value) {
    int factor = 3;
    return value * factor;
}

int main() {
    return scaled(2) + scaled(4) == 18 ? 0 : 1;
}
