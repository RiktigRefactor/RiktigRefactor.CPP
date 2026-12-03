constexpr int seconds_per_minute = 60;

int minutes(int seconds) {
    return seconds / seconds_per_minute;
}

int main() {
    return minutes(120) == 2 ? 0 : 1;
}
