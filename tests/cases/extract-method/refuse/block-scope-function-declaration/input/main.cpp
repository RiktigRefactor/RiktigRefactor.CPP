int pick(int) { return 1; }
int pick(double) { return 2; }

int main() {
    int pick(double);
    int value = 1;
    return /*[*/pick(value)/*]*/ == 2 ? 0 : 1;
}
