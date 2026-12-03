int hits = 0;

void run(bool enabled) {
    /*|*/if (enabled) {
        // first
        hits += 1;

        /* second
           spans lines */
        hits += 10;
    }
}

int main() {
    run(true);
    run(false);
    return hits == 11 ? 0 : 1;
}
