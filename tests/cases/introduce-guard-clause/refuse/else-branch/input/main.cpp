int hits = 0;

void run(bool enabled) {
    /*|*/if (enabled) {
        hits += 1;
    }
    else {
        hits += 100;
    }
}

int main() {
    run(true);
    run(false);
    return hits == 101 ? 0 : 1;
}
