int total(int a, int b) {
    int result = 0;
    if (a > b) {
        return a +
                 b +
                 1;
    } else {
        return a -
                 b;
    }
}

int main() {
    return total(3, 2) == 6 && total(1, 4) == -3 ? 0 : 1;
}
