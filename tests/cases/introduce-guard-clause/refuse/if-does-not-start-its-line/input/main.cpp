int hits = 0;

void run(bool enabled) {
    hits += 1; /*|*/if (enabled) {
        hits += 10;
    }
}

int main() {
    run(true);
    run(false);
    return hits == 12 ? 0 : 1;
}
