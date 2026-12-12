int main() {
    int low = -5;
    int high = 50;
    for (int round = 0; round < 1; ++round) {
        if (low < high) {
            /*[*/if (low < 0) {
                low = 0;
            }
            if (high > 10) {
                high = 10;
            }/*]*/
        }
    }
    return low == 0 && high == 10 ? 0 : 1;
}
