int main() {
    int total = 0;
    /*|*/for (int i = 0; i < 3; ++i) {
        switch (i) {
        case 1:
            total += 10;
            break;
        default:
            total += 1;
            break;
        }
    }
    return total == 12 ? 0 : 1;
}
