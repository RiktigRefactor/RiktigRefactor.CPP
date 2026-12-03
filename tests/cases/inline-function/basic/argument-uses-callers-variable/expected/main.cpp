int diff(int hi, int lo) {
    return hi - lo;
}

int main() {
    int a = 9;
    int b = 4;
    int hi = a + 1;
    int lo = b * 2;
    int r = hi - lo;
    return r == 2 ? 0 : 1;
}
