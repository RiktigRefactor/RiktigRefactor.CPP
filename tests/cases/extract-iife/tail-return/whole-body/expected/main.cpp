int sign(int value) {
    return [](int value) -> int {
        if (value < 0) {
            return -1;
        } else {
            return 1;
        }
    }(value);
}

int main() { return sign(-3) == -1 && sign(3) == 1 ? 0 : 1; }
