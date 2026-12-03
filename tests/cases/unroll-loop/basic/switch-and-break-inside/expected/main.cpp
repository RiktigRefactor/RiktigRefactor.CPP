int main() {
    int total = 0;
    {
        int i = 0;
        switch (i) {
        case 1:
            total += 10;
            break;
        default:
            total += 1;
            break;
        }
    }
    {
        int i = 1;
        switch (i) {
        case 1:
            total += 10;
            break;
        default:
            total += 1;
            break;
        }
    }
    {
        int i = 2;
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
