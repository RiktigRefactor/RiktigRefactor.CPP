int trace = 0;

int step(int digit) {
    trace = trace * 10 + digit;
    return digit;
}

int main() {
    int base = 100;
    int before = step(1);
    int value = /*[*/base + step(2) * step(3)/*]*/;
    int after = step(4);
    return value == 106 && before == 1 && after == 4 && (trace == 1234 || trace == 1324) ? 0 : 1;
}
