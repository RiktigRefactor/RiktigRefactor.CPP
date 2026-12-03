int scaled(int value, int /*|*/factor) {
    return value * factor;
}

template <typename T>
int viaTemplate(T value) {
    return scaled(value, 3);
}

int main() {
    return viaTemplate(2) + scaled(5, 3) == 21 ? 0 : 1;
}
