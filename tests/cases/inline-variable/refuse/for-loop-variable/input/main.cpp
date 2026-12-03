int main() {
    int sum = 0;
    for (int /*|*/i = 2; i < 3; ++sum) {
        ++i;
    }
    return sum == 1 ? 0 : 1;
}
