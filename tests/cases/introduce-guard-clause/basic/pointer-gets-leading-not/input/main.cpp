int value = 3;

int visits = 0;
int hits = 0;

void run(const int *pointer) {
    visits += 1;
    /*|*/if (pointer) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(&value);
    run(nullptr);
    return visits == 2 && hits == 11 ? 0 : 1;
}
