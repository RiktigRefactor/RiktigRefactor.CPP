int sum(int count) {
    int total = 0;
    int last = 0;
    for (int i = 0; i < count; ++i) {
        total += i;
        /*|*/last = i;
    }
    return total;
}

int main() {
    return sum(4) == 6 ? 0 : 1;
}
