#define OPEN {

int hits = 0;

void run(bool enabled) {
    /*|*/if (enabled) OPEN
        hits += 1;
    }
}

int main() {
    run(true);
    run(false);
    return hits == 1 ? 0 : 1;
}
