int main() {
    int source = 5;
    auto change = [&source] { source = 8; };
    int /*|*/copy = source;
    change();
    return copy + copy == 10 ? 0 : 1;
}
