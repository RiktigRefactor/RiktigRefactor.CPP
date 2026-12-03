constexpr int offset = -5;

int shifted(int value) {
    return value + offset;
}

int main() {
    return shifted(7) == 2 ? 0 : 1;
}
