int countdown(int start, int /*|*/step) {
    int total = 0;
    while (start > 0) {
        total += step;
        start -= 1;
        step += 1;
    }
    return total;
}

int main() {
    return countdown(3, 2) + countdown(2, 2) == 9 + 5 ? 0 : 1;
}
