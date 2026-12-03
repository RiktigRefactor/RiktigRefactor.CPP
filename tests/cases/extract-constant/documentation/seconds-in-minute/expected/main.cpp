// begin-snippet: extract-constant-after

constexpr int seconds_per_minute = 60;

int to_minutes(int seconds) {
    return seconds / seconds_per_minute;
}
// end-snippet

int main() {
    return to_minutes(180) == 3 ? 0 : 1;
}
