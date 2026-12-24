static void extracted(int &value) {
    throw value;
}

constexpr int checked(int value) {
    if (value < 0) {
        extracted(value);
    }
    return value;
}

constinit int fixedValue = checked(3);

int main() {
    try {
        checked(-1);
    } catch (int value) {
        return fixedValue == 3 && value == -1 ? 0 : 1;
    }
    return 1;
}
