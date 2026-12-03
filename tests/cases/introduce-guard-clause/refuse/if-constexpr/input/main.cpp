int hits = 0;

void run() {
    /*|*/if constexpr (sizeof(int) >= 2) {
        hits += 1;
    }
}

int main() {
    run();
    return hits == 1 ? 0 : 1;
}
