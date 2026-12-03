int one = 1;
int zero = 0;

int visits = 0;
int hits = 0;

void run(const int *pointer) {
    visits += 1;
    /*|*/if (*pointer) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(&one);
    run(&zero);
    return visits == 2 && hits == 11 ? 0 : 1;
}
