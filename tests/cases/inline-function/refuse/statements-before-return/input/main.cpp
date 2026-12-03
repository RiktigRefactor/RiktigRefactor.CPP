int f(int n) {
    int m = n + 1;
    return m * 2;
}

int main() {
    int r = /*|*/f(1);
    return r == 4 ? 0 : 1;
}
