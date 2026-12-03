int result = 0;

int twice(int value) {
    return value * 2;
}

void run(int input) {
    int base = 1;
    /*|*/if (input > 0) {
        int doubled = twice(input);
        int shifted = doubled + base;
        result += shifted;
    }
}

int main() {
    run(5);
    run(-5);
    return result == 11 ? 0 : 1;
}
