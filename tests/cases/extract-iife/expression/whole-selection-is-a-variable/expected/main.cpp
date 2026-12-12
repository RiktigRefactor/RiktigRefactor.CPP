int main() {
    int value = 41;
    int next = [](int &value) -> decltype(auto) { return (value); }(value) + 1;
    return next == 42 ? 0 : 1;
}
