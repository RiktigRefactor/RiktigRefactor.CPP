int scaled(int value, int /*|*/factor) { return value * factor; }

int main() { return scaled(3, /* factor */ 2) == 6 ? 0 : 1; }
