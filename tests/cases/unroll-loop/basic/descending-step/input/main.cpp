int main() {
    int sum = 0;
    for (int i = 10; /*|*/i > 0; i -= 4) {
        sum = sum * 10 + i;
    }
    return sum == 1062 ? 0 : 1;
}
