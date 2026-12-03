int twice(int n) {
    return n * 2;
}

int main() {
    int x = 2;
    unsigned long s = sizeof(/*|*/twice(x));
    return s == sizeof(int) ? 0 : 1;
}
