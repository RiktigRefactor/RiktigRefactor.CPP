int main() {
    int count = 0;
    /*|*/for (int i = 0; i < 3; ++i) {
        if (i == 1) {
            break;
        }
        count += 1;
    }
    return count == 1 ? 0 : 1;
}
