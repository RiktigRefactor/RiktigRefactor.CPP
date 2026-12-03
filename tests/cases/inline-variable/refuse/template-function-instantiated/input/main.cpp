template <typename T>
T twice(T value) {
    const int /*|*/factor = 2;
    return value * factor;
}

int main() {
    return twice(4) == 8 ? 0 : 1;
}
