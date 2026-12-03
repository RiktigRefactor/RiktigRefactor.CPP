int main() {
    int total = 0;
    /*|*/for (int i = 1; i < 3; ++i) {
        for (int j = 0; j < 5; ++j) {
            if (j == 2) {
                break;
            }
            total += i;
        }
    }
    return total == 6 ? 0 : 1;
}
