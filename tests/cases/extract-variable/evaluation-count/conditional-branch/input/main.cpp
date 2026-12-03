int calls = 0;

int next() {
    return ++calls;
}

int main() {
    bool useNext = false;
    int value = useNext ? /*[*/next()/*]*/ : 7;
    return value == 7 && calls == 0 ? 0 : 1;
}
