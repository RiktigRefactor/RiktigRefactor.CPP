static consteval int tripled(int value) {
    return value * 3;
}

consteval int scaled(int value) {
    int result = tripled(value);
    return result + 1;
}

int main() { return scaled(2) == 7 ? 0 : 1; }
