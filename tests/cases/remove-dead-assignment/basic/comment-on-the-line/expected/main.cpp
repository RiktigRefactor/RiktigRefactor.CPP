int f() {
    int x = 1;
    return 2;
}

int main() {
    return f() == 2 ? 0 : 1;
}
