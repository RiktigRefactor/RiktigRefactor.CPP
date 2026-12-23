int total = 0;

void addTwice(int value) { total += 2 * value; }

void add(int value) {
    int limit = 10;
    return [](int value, int limit) -> void {
        if (value > limit) {
            return;
        }
        if (value < 0) {
            return addTwice(value);
        }
        total += value;
    }(value, limit);
}

int main() {
    add(20);
    add(-1);
    add(5);
    return total == 3 ? 0 : 1;
}
