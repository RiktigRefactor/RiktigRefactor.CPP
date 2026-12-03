int hits = 0;

void run(int count) {
    if (count > /*|*/1) {
        hits += 1;
    }
}

int main() {
    run(5);
    run(0);
    return hits == 1 ? 0 : 1;
}
