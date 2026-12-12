int recorded = 0;

void note(int value) { recorded += value; }

static void record(int amount) {
    note(amount * 2);
}

int main() {
    int amount = 7;
    record(amount);
    return recorded == 14 ? 0 : 1;
}
