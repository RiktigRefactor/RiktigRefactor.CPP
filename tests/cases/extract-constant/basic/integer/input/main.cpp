int minutes(int seconds) {
    return seconds / /*[*/60/*]*/;
}

int main() {
    return minutes(120) == 2 ? 0 : 1;
}
