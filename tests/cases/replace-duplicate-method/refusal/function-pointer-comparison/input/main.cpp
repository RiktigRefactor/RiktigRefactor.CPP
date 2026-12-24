int /*keep:|*/original(int x) {
    return x;
}

int /*|*/copy(int x) {
    return x;
}

int main() {
    int (*first)(int) = original;
    int (*second)(int) = copy;
    return first != second ? 0 : 1;
}
