int hits = 0;

void run(bool a, bool b, bool c) {
    /*|*/if (a &&
        b &&
        c) {
        hits += 1;
    }
}

int main() {
    run(true, true, true);
    run(true, false, true);
    return hits == 1 ? 0 : 1;
}
