static void sumUpTo(int limit, int &total) {
    for (int i = 1; i <= limit; ++i) {
        total += i;
    }
    total *= 2;
}

int main() {
    int limit = 4;
    int total = 0;
    sumUpTo(limit, total);
    return total == 20 ? 0 : 1;
}
