int f() {
    int x = 1;
    x = 5;
    return /*|*/x;
}

int main() {
    return f() == 5 ? 0 : 1;
}
