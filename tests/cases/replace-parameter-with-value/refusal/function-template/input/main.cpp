template <typename T>
T scaled(T value, int /*|*/factor) {
    return value * factor;
}

int main() {
    return scaled(2, 3) + scaled(5, 3) == 21 ? 0 : 1;
}
