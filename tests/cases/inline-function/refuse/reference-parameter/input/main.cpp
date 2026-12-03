int bump(int& n) {
    return n + 1;
}

int main() {
    int x = 1;
    int r = /*|*/bump(x);
    return r == 2 ? 0 : 1;
}
