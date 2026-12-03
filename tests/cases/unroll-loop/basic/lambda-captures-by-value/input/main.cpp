int main() {
    int total = 0;
    /*|*/for (int i = 0; i < 3; ++i) {
        auto f = [i] { return i * 2; };
        total += f();
    }
    return total == 6 ? 0 : 1;
}
