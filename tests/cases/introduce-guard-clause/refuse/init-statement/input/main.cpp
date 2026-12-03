int hits = 0;

int compute() {
    return 3;
}

void run() {
    /*|*/if (int value = compute(); value > 2) {
        hits += value;
    }
}

int main() {
    run();
    return hits == 3 ? 0 : 1;
}
