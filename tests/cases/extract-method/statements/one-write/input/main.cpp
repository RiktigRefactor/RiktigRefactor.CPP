int main() {
    int limit = 4;
    int total = 0;
    /*[*/for (int i = 1; i <= limit; ++i) {
        total += i;
    }
    total *= 2;/*]*/
    return total == 20 ? 0 : 1;
}
