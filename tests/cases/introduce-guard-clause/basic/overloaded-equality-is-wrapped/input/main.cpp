struct Id {
    int value;
};

bool operator==(Id left, Id right) {
    return left.value == right.value;
}

int visits = 0;
int hits = 0;

void run(Id a, Id b) {
    visits += 1;
    /*|*/if (a == b) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(Id{1}, Id{1});
    run(Id{1}, Id{2});
    return visits == 2 && hits == 11 ? 0 : 1;
}
