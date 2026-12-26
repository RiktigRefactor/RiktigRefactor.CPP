#define SCALE 3

static int doubled(int product) {
    return product * 2;
}

int scaledAndDoubled(int number) {
    int product = number * SCALE;
    return doubled(product);
}

int main() { return scaledAndDoubled(5) == 30 ? 0 : 1; }
