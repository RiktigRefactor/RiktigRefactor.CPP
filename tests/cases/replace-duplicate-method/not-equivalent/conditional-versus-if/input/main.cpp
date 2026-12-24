int /*keep:|*/larger(int a, int b) {
    return a > b ? a : b;
}

int /*|*/maximum(int a, int b) {
    if (a > b) {
        return a;
    }
    return b;
}

int main() {
    return maximum(1, 2) == larger(1, 2) ? 0 : 1;
}
