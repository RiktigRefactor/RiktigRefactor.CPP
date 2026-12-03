int countdown(int start) {
    int step = 2;
    int total = 0;
    while (start > 0) {
        total += step;
        start -= 1;
        step += 1;
    }
    return total;
}

int main() {
    return countdown(3) + countdown(2) == 9 + 5 ? 0 : 1;
}
