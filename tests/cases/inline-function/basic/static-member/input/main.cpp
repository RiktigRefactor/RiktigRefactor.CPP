struct Math {
    static int square(int n) {
        return n * n;
    }
};

int main() {
    int r = Math::/*|*/square(5);
    return r == 25 ? 0 : 1;
}
