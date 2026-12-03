int calls = 0;

int next() {
    return ++calls;
}

int main() {
    int result = next() + 10;
    return result == 11 && calls == 1 ? 0 : 1;
}
