int score(int points) {
    int result = 0;
    if (points < 10) {
        return points;
    } else if (points < 20) {
        return points + result;
    } else {
        return 20;
    }
}

int main() {
    return score(5) == 5 && score(15) == 15 && score(30) == 20 ? 0 : 1;
}
