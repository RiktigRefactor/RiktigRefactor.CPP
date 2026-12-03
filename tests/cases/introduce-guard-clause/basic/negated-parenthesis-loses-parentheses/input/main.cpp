int visits = 0;
int hits = 0;

void run(bool a, bool b) {
    visits += 1;
    /*|*/if (!(a && b)) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(true, true);
    run(true, false);
    return visits == 2 && hits == 11 ? 0 : 1;
}
