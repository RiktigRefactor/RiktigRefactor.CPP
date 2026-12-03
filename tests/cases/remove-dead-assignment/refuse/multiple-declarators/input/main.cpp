int f() {
    int used = 1, /*|*/unused = 2;
    return used;
}

int main() {
    return f() == 1 ? 0 : 1;
}
