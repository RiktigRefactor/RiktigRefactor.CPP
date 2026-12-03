int calls = 0;
int hits = 0;

int next() {
    return ++calls;
}

void run() {
    /*|*/if (next() > 1) {
        hits += 1;
    }
}

int main() {
    run();
    run();
    return calls == 2 && hits == 1 ? 0 : 1;
}
