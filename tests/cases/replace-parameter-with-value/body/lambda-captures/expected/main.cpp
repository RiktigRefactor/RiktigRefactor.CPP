int run(int x) {
    int offset = 10;
    auto byValue = [offset](int v) { return v + offset; };
    auto byReference = [&offset](int v) { offset += v; return offset; };
    int a = byValue(x);
    int b = byReference(x);
    return a + b;
}

int main() {
    return run(1) + run(2) == (11 + 11) + (12 + 12) ? 0 : 1;
}
