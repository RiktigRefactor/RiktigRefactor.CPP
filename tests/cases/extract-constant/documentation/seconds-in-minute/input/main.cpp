// begin-snippet: extract-constant-before

int to_minutes(int seconds) {
    return seconds / /*[*/60/*]*/;
}
// end-snippet

int main() {
    return to_minutes(180) == 3 ? 0 : 1;
}
