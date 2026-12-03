int combine(int base, int step, int /*|*/count) {
    return base + step * count;
}

int main() {
    return combine(1, 2, 3) + combine(5, 1, 3) == 7 + 8 ? 0 : 1;
}
