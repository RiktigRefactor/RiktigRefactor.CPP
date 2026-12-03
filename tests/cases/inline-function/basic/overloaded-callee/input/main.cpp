int pick(int n) {
    return n + 100;
}

int pick(long n) {
    return n > 0 ? 1 : 0;
}

int main() {
    int r = /*|*/pick(5) - 100;
    return r == 5 ? 0 : (pick(5L) == 1 ? 2 : 1);
}
