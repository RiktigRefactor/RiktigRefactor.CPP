int main() {
    struct Pair {
        int a;
        int b;
    };
    Pair pair{2, 3};
    int sum = /*[*/pair.a + pair.b/*]*/;
    return sum == 5 ? 0 : 1;
}
