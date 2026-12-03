int combine(int base, int count) {
    int step = 2;
    return base + step * count;
}

int main() {
    return combine(1, 3) + combine(5, 1) == 7 + 7 ? 0 : 1;
}
