int main() {
    int sum = 0;
    for (int i = -1; i <= 1; i++/*|*/) {
        sum += i * 10;
    }
    return sum == 0 ? 0 : 1;
}
