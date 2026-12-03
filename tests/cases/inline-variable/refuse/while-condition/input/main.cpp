int calls = 0;

int bump() {
    return ++calls;
}

int main() {
    int /*|*/value = bump();
    int rounds = 0;
    while (value < 3 && rounds < 2) {
        ++rounds;
    }
    return rounds == 2 && calls == 1 ? 0 : 1;
}
