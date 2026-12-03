struct Number {
    int value;
};

int operator+(Number left, int /*|*/right) {
    return left.value + right;
}

int main() {
    Number n{1};
    return (n + 2) + (n + 2) == 6 ? 0 : 1;
}
