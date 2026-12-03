int triple(int n) {
    return n * 3;
}

int main() {
    auto f = [](int v) {
        return /*|*/triple(v) + 1;
    };
    return f(2) == 7 ? 0 : 1;
}
