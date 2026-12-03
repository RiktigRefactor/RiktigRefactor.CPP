short next(short n) {
    return n + 1;
}

int main() {
    short big = 32767;
    int r = /*|*/next(big);
    return r < 0 ? 0 : 1;
}
