int calls = 0;

int next() {
    return ++calls;
}

int f() {
    int x = 0;
    /*|*/x = next();
    return 1;
}

int main() {
    return f() == 1 && calls == 1 ? 0 : 1;
}
