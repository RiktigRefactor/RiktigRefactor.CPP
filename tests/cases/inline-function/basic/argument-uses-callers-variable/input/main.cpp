int diff(int hi, int lo) {
    return hi - lo;
}

int main() {
    int a = 9;
    int b = 4;
    int r = /*|*/diff(a + 1, b * 2);
    return r == 2 ? 0 : 1;
}
