bool below(int n) {
    return n < 3;
}

int main() {
    int i = 0;
    while (/*|*/below(i)) {
        ++i;
    }
    return i == 3 ? 0 : 1;
}
