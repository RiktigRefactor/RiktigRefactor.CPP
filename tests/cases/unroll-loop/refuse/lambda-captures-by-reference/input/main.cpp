int main() {
    int total = 0;
    /*|*/for (int i = 0; i < 3; ++i) {
        auto f = [&i] { return i; };
        total += f();
    }
    return total == 3 ? 0 : 1;
}
