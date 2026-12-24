static int extracted(int value) {
    if (value > 9) {
        return 9;
    }
    return value;
}

auto clamp(int value) {
    return extracted(value);
}

int main() {
    static_assert(__is_same(decltype(clamp(1)), int));
    return clamp(12) == 9 && clamp(3) == 3 ? 0 : 1;
}
