int /*keep:|*/half(int x) {
    return x / 2;
}

long /*|*/halfLong(int x) {
    return x / 2;
}

int main() {
    return halfLong(4) == 2 && half(4) == 2 ? 0 : 1;
}
