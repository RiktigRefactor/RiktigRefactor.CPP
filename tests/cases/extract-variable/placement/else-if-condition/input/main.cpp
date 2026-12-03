int sign(int n) {
    if (n < 0) {
        return -1;
    } else if (/*[*/n * 2/*]*/ > 0) {
        return 1;
    }
    return 0;
}

int main() {
    return sign(3) == 1 && sign(-3) == -1 && sign(0) == 0 ? 0 : 1;
}
