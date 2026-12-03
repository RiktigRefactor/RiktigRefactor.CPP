int main() {
    int calls = 0;
    auto next = [&calls] { return ++calls; };
    decltype(/*[*/next()/*]*/) other = 4;
    return other == 4 && calls == 0 ? 0 : 1;
}
