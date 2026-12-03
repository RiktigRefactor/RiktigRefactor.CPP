int main() {
    int count = 0;
    /*|*/for (int i = 0; i < 4; ++i) {
        count += 1;
        if (i == 0) {
            i = 2;
        }
    }
    return count == 2 ? 0 : 1;
}
