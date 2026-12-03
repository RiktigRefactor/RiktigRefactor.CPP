int main() {
    int total = 0;
    /*|*/for (int i = 0; i < 2; ++i) {
        int doubled = i * 2;
        total += doubled;
    }
    return total == 2 ? 0 : 1;
}
