int hits = 0;

void run(int mode) {
    if (mode == 0) {
        hits += 1;
    } else /*|*/if (mode == 1) {
        hits += 10;
    }
}

int main() {
    run(0);
    run(1);
    return hits == 11 ? 0 : 1;
}
