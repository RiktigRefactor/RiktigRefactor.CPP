volatile bool gate = true;
int hits = 0;

void run() {
    /*|*/if (gate) {
        hits += 1;
    }
}

int main() {
    run();
    gate = false;
    run();
    return hits == 1 ? 0 : 1;
}
