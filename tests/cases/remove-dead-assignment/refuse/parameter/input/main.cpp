int f(int n) {
    /*|*/n = 5;
    return 1;
}

int main() {
    return f(2) == 1 ? 0 : 1;
}
