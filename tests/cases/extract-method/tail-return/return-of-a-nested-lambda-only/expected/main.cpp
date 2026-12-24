int result = 0;

static void extracted(int value) {
    auto twice = [](int number) { return number * 2; };
    result = twice(value);
}

void store(int value) {
    extracted(value);
}

int main() {
    store(4);
    return result == 8 ? 0 : 1;
}
