#define TWICE(expression) ((expression) + (expression))

int scaled(int value, int /*|*/factor) {
    return value * factor;
}

int main() {
    return TWICE(scaled(2, 3)) + scaled(5, 3) == 27 ? 0 : 1;
}
