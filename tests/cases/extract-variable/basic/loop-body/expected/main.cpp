int main() {
    int sum = 0;
    for (int i = 0; i < 4; ++i) {
        auto next = i + 1;
        sum += next;
    }
    return sum == 10 ? 0 : 1;
}
