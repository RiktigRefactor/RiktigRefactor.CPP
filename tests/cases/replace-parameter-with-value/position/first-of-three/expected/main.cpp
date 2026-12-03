int combine(int step, int count) {
    int base = 10;
    return base + step * count;
}

int main() {
    return combine(2, 3) + combine(4, 1) == 30 ? 0 : 1;
}
