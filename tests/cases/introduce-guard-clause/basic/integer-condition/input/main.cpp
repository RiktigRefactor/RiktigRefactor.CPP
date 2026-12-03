int visits = 0;
int hits = 0;

void run(int count) {
    visits += 1;
    /*|*/if (count) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(0);
    run(5);
    return visits == 2 && hits == 11 ? 0 : 1;
}
