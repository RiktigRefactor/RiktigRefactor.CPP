int main() {
    int calls = 0;
    auto next = [&calls] { return ++calls; };
    unsigned size = sizeof(/*[*/next()/*]*/);
    return size == sizeof(int) && calls == 0 ? 0 : 1;
}
