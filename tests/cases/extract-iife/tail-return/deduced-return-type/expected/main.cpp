auto clamp(int value) {
    return [](int value) -> int {
        if (value > 9) {
            return 9;
        }
        return value;
    }(value);
}

int main() {
    static_assert(__is_same(decltype(clamp(1)), int));
    return clamp(12) == 9 && clamp(3) == 3 ? 0 : 1;
}
