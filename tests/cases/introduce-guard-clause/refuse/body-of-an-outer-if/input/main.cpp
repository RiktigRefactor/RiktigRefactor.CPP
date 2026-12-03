int hits = 0;

void run(bool outer, bool inner) {
    if (outer) {
        hits += 1;
        /*|*/if (inner) {
            hits += 10;
        }
    }
    hits += 100;
}

int main() {
    run(true, true);
    run(true, false);
    return hits == 212 ? 0 : 1;
}
