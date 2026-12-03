int main() {
    int sum = 0;
    for (int i = 0; i < 4; ++i) {
        sum += /*[*/i + 1/*]*/;
    }
    return sum == 10 ? 0 : 1;
}
