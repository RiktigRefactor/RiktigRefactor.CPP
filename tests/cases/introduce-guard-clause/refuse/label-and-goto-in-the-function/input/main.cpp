int hits = 0;

void run(bool enabled) {
    int tries = 0;
again:
    tries += 1;
    if (tries < 2) {
        goto again;
    }
    /*|*/if (enabled) {
        hits += tries;
    }
}

int main() {
    run(true);
    run(false);
    return hits == 2 ? 0 : 1;
}
