int main() {
    int source = 5;
    int /*|*/copy = source;
    source = 7;
    return copy == 5 ? 0 : 1;
}
