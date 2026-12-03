int main() {
    int total = 0;
    {
        int i = 1;
        for (int j = 0; j < 5; ++j) {
            if (j == 2) {
                break;
            }
            total += i;
        }
    }
    {
        int i = 2;
        for (int j = 0; j < 5; ++j) {
            if (j == 2) {
                break;
            }
            total += i;
        }
    }
    return total == 6 ? 0 : 1;
}
