int hours(int seconds) {
    return seconds / (/*[*/60 * 60/*]*/);
}

int main() { return hours(7200) == 2 ? 0 : 1; }
