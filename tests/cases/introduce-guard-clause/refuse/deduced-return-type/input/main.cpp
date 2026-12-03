int hits = 0;

auto run(bool enabled) {
    /*|*/if (enabled) {
        hits += 1;
    }
}

int main() {
    run(true);
    run(false);
    return hits == 1 ? 0 : 1;
}
