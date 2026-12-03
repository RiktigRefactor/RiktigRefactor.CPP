bool isPositive(int value) {
    return value > 0;
}

int visits = 0;
int hits = 0;

void run(int value) {
    visits += 1;
    /*|*/if (isPositive(value)) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(1);
    run(-1);
    return visits == 2 && hits == 11 ? 0 : 1;
}
