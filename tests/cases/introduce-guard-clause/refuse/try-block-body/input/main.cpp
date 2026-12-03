int hits = 0;

void run(bool enabled) {
    try {
        hits += 1;
        /*|*/if (enabled) {
            hits += 10;
        }
    } catch (...) {
        hits += 1000;
    }
    hits += 100;
}

int main() {
    run(true);
    run(false);
    return hits == 212 ? 0 : 1;
}
