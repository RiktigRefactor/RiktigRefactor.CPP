struct Box {
    int total;
    Box(int a, int /*|*/b) : total(a * b) {}
};

int main() {
    Box x(2, 3);
    Box y(4, 3);
    return x.total + y.total == 18 ? 0 : 1;
}
