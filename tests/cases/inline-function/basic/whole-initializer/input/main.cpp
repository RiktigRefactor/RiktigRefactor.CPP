int twice(int n) {
    return n * 2;
}

int main() {
    int x = 4;
    int r = /*|*/twice(x);
    return r == 8 ? 0 : 1;
}
