int main() {
    int count = 0;
    /*|*/for (int i = 0; i < 3; ++i) {
        if (i == 1) {
            continue;
        }
        count += 1;
    }
    return count == 2 ? 0 : 1;
}
