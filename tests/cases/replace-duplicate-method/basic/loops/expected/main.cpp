int sumTo(int limit) {
    int total = 0;
    for (int i = 1; i <= limit; ++i) {
        total += i;
    }
    while (total > 1000) {
        total -= 1000;
    }
    return total;
}

int main() {
    return sumTo(10) == 55 && sumTo(10) == 55 ? 0 : 1;
}
