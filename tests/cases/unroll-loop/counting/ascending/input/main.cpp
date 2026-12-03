int main() {
    int sum = 0;
    /*|*/for (int i = 1; i < 4; ++i) {
        sum += i * 10;
    }
    return sum == 60 ? 0 : 1;
}
