int hits = 0;

void run(bool enabled) {
    /*|*/hits += 1;
    if (enabled) {
        hits += 10;
    }
}

int main() {
    run(true);
    return hits == 11 ? 0 : 1;
}
