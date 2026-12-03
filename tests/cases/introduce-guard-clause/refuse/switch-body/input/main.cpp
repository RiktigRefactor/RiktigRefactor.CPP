int hits = 0;

void run(int selector, bool enabled) {
    switch (selector) {
    case 1:
        hits += 1;
        /*|*/if (enabled) {
            hits += 10;
        }
    }
    hits += 100;
}

int main() {
    run(1, true);
    run(1, false);
    return hits == 212 ? 0 : 1;
}
