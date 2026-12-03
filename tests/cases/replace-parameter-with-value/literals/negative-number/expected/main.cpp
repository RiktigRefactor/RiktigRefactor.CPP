int shifted(int value) {
    int delta = -3;
    return value + delta;
}

int main() {
    return shifted(10) + shifted(1) == 5 ? 0 : 1;
}
