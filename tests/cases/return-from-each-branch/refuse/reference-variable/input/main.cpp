int &f(int &target, bool a) {
    int &result = target;
    if (a) {
        result = 1;
    } else {
        result = 2;
    }
    return /*|*/result;
}

int main() {
    return [] { int x = 0; return f(x, true) == 1 && x == 1; }() ? 0 : 1;
}
