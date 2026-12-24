int /*keep:|*/keep(int x) {
    return 1;
}

int /*|*/keepLong(long x) {
    return 1;
}

int main() {
    return keepLong(3L) == 1 && keep(3) == 1 ? 0 : 1;
}
