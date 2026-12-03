int hits = 0;

void run(bool enabled) {
    /*|*/if (enabled) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(true);
    run(false);
    return hits == 11 ? 0 : 1;
}
