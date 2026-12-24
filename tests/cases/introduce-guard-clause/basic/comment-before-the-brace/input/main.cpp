int hits = 0;

void run(bool enabled) {
    /*|*/if (enabled) /* do it */ {
        hits += 1;
    }
}

int main() {
    run(true);
    run(false);
    return hits == 1 ? 0 : 1;
}
