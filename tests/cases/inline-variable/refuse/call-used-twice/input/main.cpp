int calls = 0;

int bump() {
    return ++calls;
}

int main() {
    int /*|*/value = bump();
    int total = value + value;
    return total == 2 && calls == 1 ? 0 : 1;
}
