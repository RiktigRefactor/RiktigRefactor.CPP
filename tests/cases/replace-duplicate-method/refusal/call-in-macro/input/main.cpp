int /*keep:|*/id(int x) {
    return x;
}

int /*|*/same(int x) {
    return x;
}

#define SAME_OF(v) same(v)

int main() {
    return SAME_OF(2) == 2 && id(2) == 2 ? 0 : 1;
}
