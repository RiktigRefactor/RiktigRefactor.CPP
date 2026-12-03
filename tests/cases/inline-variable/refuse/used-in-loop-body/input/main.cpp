int calls = 0;

int bump() {
    return ++calls;
}

int main() {
    int /*|*/step = bump();
    int sum = 0;
    for (int index = 0; index < 3; ++index) {
        sum += step;
    }
    return sum == 3 && calls == 1 ? 0 : 1;
}
