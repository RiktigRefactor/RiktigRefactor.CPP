int hits = 0;

void run(bool enabled) {
    /*|*/if (enabled // when
    ) {
        hits += 1;
    }
}

int main() {
    run(true);
    return hits == 1 ? 0 : 1;
}
