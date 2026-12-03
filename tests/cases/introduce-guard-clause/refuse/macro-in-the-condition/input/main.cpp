#define EITHER first || second

int hits = 0;

void run(bool first, bool second) {
    /*|*/if (EITHER) {
        hits += 1;
    }
}

int main() {
    run(false, true);
    run(false, false);
    return hits == 1 ? 0 : 1;
}
