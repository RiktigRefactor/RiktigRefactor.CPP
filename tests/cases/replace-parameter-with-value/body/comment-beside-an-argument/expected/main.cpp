int scaled(int value) { int factor = 2; return value * factor; }

int main() { return scaled(3) == 6 ? 0 : 1; }
