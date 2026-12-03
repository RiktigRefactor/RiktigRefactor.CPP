int triple(int n) {
    return n * 3;
}

int main() {
    auto f = [](int v) {
        int n = v;
        return (n * 3) + 1;
    };
    return f(2) == 7 ? 0 : 1;
}
