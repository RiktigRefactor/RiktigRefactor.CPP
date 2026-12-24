int /*keep:|*/id(int x) {
    return x;
}

// Returns its argument unchanged.
int /*|*/same(int x) {
    return x;
}

int main() {
    return same(2) == 2 && id(2) == 2 ? 0 : 1;
}
