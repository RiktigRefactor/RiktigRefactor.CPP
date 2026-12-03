int visits = 0;
int hits = 0;

void run(bool a, bool b, bool c) {
    visits += 1;
    /*|*/if (a ? b : c) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(true, true, false);
    run(false, true, false);
    return visits == 2 && hits == 11 ? 0 : 1;
}
