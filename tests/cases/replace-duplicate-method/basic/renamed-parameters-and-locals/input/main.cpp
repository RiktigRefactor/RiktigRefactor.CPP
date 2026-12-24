int /*keep:|*/average(int first, int second) {
    int sum = first + second;
    return sum / 2;
}

int /*|*/mean(int a, int b) {
    int total = a + b;
    return total / 2;
}

int main() {
    return mean(4, 8) == average(4, 8) && mean(1, 3) == 2 ? 0 : 1;
}
