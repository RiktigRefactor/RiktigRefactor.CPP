bool positive(int n) {
    return n > 0;
}

int main() {
    int x = 3;
    if (/*|*/positive(x) && x < 10) {
        return 0;
    }
    return 1;
}
