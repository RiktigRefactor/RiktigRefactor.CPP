int f() {
    int /*|*/x;
    return 1;
}

int main() {
    return f() == 1 ? 0 : 1;
}
