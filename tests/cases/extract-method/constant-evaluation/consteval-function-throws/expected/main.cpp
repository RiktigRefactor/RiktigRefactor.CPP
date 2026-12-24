static void extracted(int &value) {
    throw value;
}

consteval int checked(int value) {
    if (value < 0) {
        extracted(value);
    }
    return value;
}

int main() { return checked(3) == 3 ? 0 : 1; }
