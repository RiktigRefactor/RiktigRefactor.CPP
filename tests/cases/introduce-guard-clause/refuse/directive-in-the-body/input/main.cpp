int hits = 0;

void run(bool enabled) {
    /*|*/if (enabled) {
        hits += 1;
#ifdef EXTRA
        hits += 10;
#endif
    }
}

int main() {
    run(true);
    run(false);
    return hits == 1 ? 0 : 1;
}
