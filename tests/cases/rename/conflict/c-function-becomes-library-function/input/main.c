int /*|*/magnitude(int value) { return value < 0 ? -value : value; }

int main(void) { return magnitude(-5) == 5 ? 0 : 1; }
