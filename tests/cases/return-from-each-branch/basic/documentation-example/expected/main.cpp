// begin-snippet: return-from-each-branch-after
int score(int points, bool bonus) {
    int result = 10;
    if (points < 5) {
        return points;
    } else if (bonus) {
        return result + points * 2;
    } else {
        return points;
    }
}
// end-snippet

int main() {
    return score(3, false) == 3 && score(7, true) == 24 && score(7, false) == 7 ? 0 : 1;
}
