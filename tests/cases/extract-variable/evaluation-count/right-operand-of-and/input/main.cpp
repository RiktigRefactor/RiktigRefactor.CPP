int calls = 0;

int next() {
    return ++calls;
}

int main() {
    int n = 0;
    if (n > 0 && /*[*/next()/*]*/ > 0) {
        return 2;
    }
    return calls == 0 ? 0 : 1;
}
