int half(int value) {
    return value / 2;
}

int main() {
    int value = 10;
    int r = /*|*/half(value + 2);
    return r == 6 ? 0 : 1;
}
