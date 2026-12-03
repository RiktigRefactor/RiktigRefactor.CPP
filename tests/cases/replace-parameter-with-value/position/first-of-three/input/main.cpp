int combine(int /*|*/base, int step, int count) {
    return base + step * count;
}

int main() {
    return combine(10, 2, 3) + combine(10, 4, 1) == 30 ? 0 : 1;
}
