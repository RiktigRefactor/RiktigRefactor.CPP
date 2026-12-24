int /*keep:|*/id(int x) {
    return x;
}

int /*|*/same(int x) {
    return x;
}

int main() {
    int (*f)(int) = &same;
    return f(2) == 2 && id(2) == 2 ? 0 : 1;
}
