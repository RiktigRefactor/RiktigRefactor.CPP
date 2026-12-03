int combine(int base, int step) {
    int count = 3;
    return base + step * count;
}

int main() {
    return combine(1, 2) + combine(5, 1) == 7 + 8 ? 0 : 1;
}
