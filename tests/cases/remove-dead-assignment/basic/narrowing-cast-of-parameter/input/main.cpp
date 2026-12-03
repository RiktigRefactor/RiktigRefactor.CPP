int f(int n) {
    short small = 0;
    /*|*/small = static_cast<short>(n);
    return n;
}

int main() {
    return f(70000) == 70000 ? 0 : 1;
}
