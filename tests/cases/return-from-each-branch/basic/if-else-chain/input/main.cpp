int score(int points) {
    int result = 0;
    if (points < 10) {
        result = points;
    } else if (points < 20) {
        result = points + result;
    } else {
        result = 20;
    }
    return /*|*/result;
}

int main() {
    return score(5) == 5 && score(15) == 15 && score(30) == 20 ? 0 : 1;
}
