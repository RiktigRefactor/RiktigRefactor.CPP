int main() {
    const int n = 3;
    auto read = [&] { return /*|*/n; };
    return read() == 3 ? 0 : 1;
}
