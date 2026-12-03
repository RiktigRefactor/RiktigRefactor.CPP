int main() {
    int count = 0;
    bool run = true;
    if (run)
        /*|*/for (int i = 0; i < 2; ++i) {
            count += 1;
        }
    return count == 2 ? 0 : 1;
}
