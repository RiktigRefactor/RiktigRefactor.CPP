int f() {
    int scratch = 0;
    return 1;
}

int main() {
    return f() == 1 ? 0 : 1;
}
