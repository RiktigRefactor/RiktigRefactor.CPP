struct Positive {
    bool operator()(int value) const {
        return value > 0;
    }
};

int visits = 0;
int hits = 0;

void run(Positive isPositive, int value) {
    visits += 1;
    /*|*/if (isPositive(value)) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(Positive{}, 1);
    run(Positive{}, -1);
    return visits == 2 && hits == 11 ? 0 : 1;
}
