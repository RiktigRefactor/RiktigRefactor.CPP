int /*keep:|*/clamp(int value) {
    return value < 0 ? 0 : value;
}

int limit(int value);

int main() {
    return limit(-5) == 0 && limit(5) == 5 && clamp(-1) == 0 ? 0 : 1;
}

int /*|*/limit(int input) {
    return input < 0 ? 0 : input;
}
