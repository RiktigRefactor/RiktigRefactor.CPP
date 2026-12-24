int /*keep:|*/sumTo(int limit) {
    int total = 0;
    for (int i = 1; i <= limit; ++i) {
        total += i;
    }
    while (total > 1000) {
        total -= 1000;
    }
    return total;
}

int /*|*/addUpTo(int count) {
    int result = 0;
    for (int k = 1; k <= count; ++k) {
        result += k;
    }
    while (result > 1000) {
        result -= 1000;
    }
    return result;
}

int main() {
    return addUpTo(10) == 55 && sumTo(10) == 55 ? 0 : 1;
}
