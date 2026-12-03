int visits = 0;
int total = 0;

void sumEvens() {
    for (int i = 0; i < 4; ++i) {
        visits += 1;
        if (!(i % 2 == 0)) continue;
        total += i;
        total += 10;
    }
}

int main() {
    sumEvens();
    return visits == 4 && total == 22 ? 0 : 1;
}
