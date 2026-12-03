const bool on[] = {false, true};
const bool off[] = {true, false};

int visits = 0;
int hits = 0;

void run(const bool *flags) {
    visits += 1;
    /*|*/if (flags[1]) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(on);
    run(off);
    return visits == 2 && hits == 11 ? 0 : 1;
}
