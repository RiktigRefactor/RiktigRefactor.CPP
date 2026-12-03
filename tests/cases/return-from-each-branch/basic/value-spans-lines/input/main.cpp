int total(int a, int b) {
    int result = 0;
    if (a > b) {
        result = a +
                 b +
                 1;
    } else {
        result = a -
                 b;
    }
    return /*|*/result;
}

int main() {
    return total(3, 2) == 6 && total(1, 4) == -3 ? 0 : 1;
}
