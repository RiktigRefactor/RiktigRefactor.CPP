int /*keep:|*/same(int x) {
    return x;
}

int main() {
    return /*|*/same(1) == 1 ? 0 : 1;
}
