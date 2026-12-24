int /*keep:|*/one() noexcept {
    return 1;
}

int /*|*/uno() {
    return 1;
}

int main() {
    return uno() == 1 && one() == 1 ? 0 : 1;
}
