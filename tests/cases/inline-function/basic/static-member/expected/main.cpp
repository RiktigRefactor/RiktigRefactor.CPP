struct Math {
    static int square(int n) {
        return n * n;
    }
};

int main() {
    int n = 5;
    int r = n * n;
    return r == 25 ? 0 : 1;
}
