int f() {
    int previous = 0;
    int sum = 0;
    for (int i = 1; i <= 3; ++i) {
        sum += previous;
        /*|*/previous = i;
    }
    return sum;
}

int main() {
    return f() == 3 ? 0 : 1;
}
