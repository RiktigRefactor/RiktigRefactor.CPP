int calls = 0;

int bump() {
    return ++calls;
}

int main() {
    int /*|*/value = bump();
    calls = calls + 5;
    return value == 1 ? 0 : 1;
}
