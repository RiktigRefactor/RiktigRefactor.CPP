int visits = 0;
int hits = 0;

void run(bool blocked) {
    visits += 1;
    /*|*/if (not blocked) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(true);
    run(false);
    return visits == 2 && hits == 11 ? 0 : 1;
}
