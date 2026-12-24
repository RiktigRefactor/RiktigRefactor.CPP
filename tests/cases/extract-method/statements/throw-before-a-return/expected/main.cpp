static void extracted(int value) {
    int odd = value;
    throw odd;
}

int half(int value) {
    if (value % 2 != 0) {
        extracted(value);
    }
    return value / 2;
}

int main() {
    try {
        half(7);
    } catch (int odd) {
        return odd == 7 && half(6) == 3 ? 0 : 1;
    }
    return 1;
}
