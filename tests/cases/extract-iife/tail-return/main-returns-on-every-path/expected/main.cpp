int main() {
    int value = 3;
    return [](int value) -> int {
        if (value == 3) {
            return 0;
        }
        return 1;
    }(value);
}
