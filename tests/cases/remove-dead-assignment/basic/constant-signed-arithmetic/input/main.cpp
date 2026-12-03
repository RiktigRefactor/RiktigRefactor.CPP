int f() {
    int scratch = 0;
    /*|*/scratch = 2 * 21 - (3 << 2);
    return 1;
}

int main() {
    return f() == 1 ? 0 : 1;
}
