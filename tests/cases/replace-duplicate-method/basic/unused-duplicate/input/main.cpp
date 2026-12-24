int /*keep:|*/twice(int x) {
    return x + x;
}

int /*|*/doubled(int y) {
    return y + y;
}

int main() {
    return twice(4) == 8 ? 0 : 1;
}
