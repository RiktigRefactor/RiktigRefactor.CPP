int calls = 0;

int touch() {
    return ++calls;
}

bool positive(int n) {
    return n > 0;
}

int main() {
    int x = 1;
    if (x == 0) {
        return 2;
    } else if (/*|*/positive(touch())) {
        return calls == 1 ? 0 : 3;
    }
    return 1;
}
