int /*|*/f() {
    int x = 1;
    x = 5;
    return 2;
}

int main() {
    return f() == 2 ? 0 : 1;
}
