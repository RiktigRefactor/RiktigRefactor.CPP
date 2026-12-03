int scaled(int value, bool /*|*/safe) noexcept(noexcept(safe)) {
    return safe ? value : 0;
}

int main() {
    return scaled(2, true) + scaled(5, true) == 7 ? 0 : 1;
}
