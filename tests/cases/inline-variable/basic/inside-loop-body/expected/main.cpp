int main() {
    int sum = 0;
    for (int index = 0; index < 4; ++index) {
        sum += 2;
    }
    return sum == 8 ? 0 : 1;
}
