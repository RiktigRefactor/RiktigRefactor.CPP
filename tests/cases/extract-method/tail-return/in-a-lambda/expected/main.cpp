static constexpr double extracted(int value) {
    if (value < 0) {
        return 0;
    }
    return value / 2.0;
}

int main() {
    auto half = [](int value) -> double {
        return extracted(value);
    };
    return half(-1) == 0 && half(3) == 1.5 ? 0 : 1;
}
