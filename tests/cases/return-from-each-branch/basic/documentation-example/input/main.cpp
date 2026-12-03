// begin-snippet: return-from-each-branch-before
int score(int points, bool bonus) {
    int result = 10;
    if (points < 5) {
        result = points;
    } else if (bonus) {
        result = result + points * 2;
    } else {
        result = points;
    }
    return /*|*/result;
}
// end-snippet

int main() {
    return score(3, false) == 3 && score(7, true) == 24 && score(7, false) == 7 ? 0 : 1;
}
