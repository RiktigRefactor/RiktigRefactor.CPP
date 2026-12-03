int hits = 0;

void run(bool enabled) {
    {
        /*|*/if (enabled) {
            hits += 1;
        }
    }
    hits += 100;
}

int main() {
    run(true);
    run(false);
    return hits == 201 ? 0 : 1;
}
