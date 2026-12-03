int f() {
    int /*|*/x = 1;
    x = 2;
    return 3;
}

int main() {
    return f() == 3 ? 0 : 1;
}
