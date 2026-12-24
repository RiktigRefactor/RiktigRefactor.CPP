int /*keep:|*/id(int x) {
    return x;
}

int /*|*/same(int x) {
    return x;
}

template <typename T>
int viaTemplate(T v) {
    return same(2) + static_cast<int>(sizeof(T)) - 1;
}

int main() {
    return viaTemplate(2) == 5 && id(2) == 2 ? 0 : 1;
}
