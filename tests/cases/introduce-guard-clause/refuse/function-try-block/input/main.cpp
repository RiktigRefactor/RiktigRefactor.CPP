int hits = 0;

void run(bool enabled)
try {
    hits += 1;
    /*|*/if (enabled) {
        hits += 10;
    }
} catch (...) {
    hits += 1000;
}

int main() {
    run(true);
    run(false);
    return hits == 12 ? 0 : 1;
}
