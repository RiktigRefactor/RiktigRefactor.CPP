int trace = 0;

int step(int digit) {
    trace = trace * 10 + digit;
    return digit;
}

static int combine(int base) {
    return base + step(2) * step(3);
}

int main() {
    int base = 100;
    int before = step(1);
    int value = combine(base);
    int after = step(4);
    return value == 106 && before == 1 && after == 4 && (trace == 1234 || trace == 1324) ? 0 : 1;
}
