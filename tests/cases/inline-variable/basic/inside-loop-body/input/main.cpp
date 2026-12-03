int main() {
    int sum = 0;
    for (int index = 0; index < 4; ++index) {
        const int step = 2;
        sum += /*|*/step;
    }
    return sum == 8 ? 0 : 1;
}
