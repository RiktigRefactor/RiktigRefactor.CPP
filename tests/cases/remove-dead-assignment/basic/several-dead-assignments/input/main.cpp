int f() {
    int scratch = 0;
    scratch = 1;
    /*|*/scratch = 2;
    scratch = 3;
    return 9;
}

int main() {
    return f() == 9 ? 0 : 1;
}
