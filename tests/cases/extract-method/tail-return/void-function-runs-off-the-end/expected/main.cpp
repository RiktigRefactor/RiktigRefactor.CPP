int total = 0;

void addTwice(int value) { total += 2 * value; }

static void extracted(int value, int limit) {
    if (value > limit) {
        return;
    }
    if (value < 0) {
        return addTwice(value);
    }
    total += value;
}

void add(int value) {
    int limit = 10;
    return extracted(value, limit);
}

int main() {
    add(20);
    add(-1);
    add(5);
    return total == 3 ? 0 : 1;
}
