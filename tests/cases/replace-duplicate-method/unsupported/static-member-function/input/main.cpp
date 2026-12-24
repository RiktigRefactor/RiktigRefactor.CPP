struct Maths {
    static int /*keep:|*/triple(int x) { return 3 * x; }
    static int /*|*/thrice(int x) { return 3 * x; }
};

int main() {
    return Maths::thrice(2) == 6 && Maths::triple(2) == 6 ? 0 : 1;
}
