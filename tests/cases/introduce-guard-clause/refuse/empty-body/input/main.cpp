int hits = 0;

void run(bool enabled) {
    hits += 1;
    /*|*/if (enabled) {
    }
}

int main() {
    run(true);
    return hits == 1 ? 0 : 1;
}
