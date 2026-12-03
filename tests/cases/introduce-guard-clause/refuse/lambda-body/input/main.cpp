int hits = 0;

void run(bool enabled) {
    auto lambda = [&](bool on) {
        /*|*/if (on) {
            hits += 1;
        }
    };
    lambda(enabled);
}

int main() {
    run(true);
    run(false);
    return hits == 1 ? 0 : 1;
}
