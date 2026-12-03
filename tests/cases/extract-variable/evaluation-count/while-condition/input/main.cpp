int main() {
    int n = 3;
    int steps = 0;
    while (/*[*/n - steps/*]*/ > 0) {
        ++steps;
    }
    return steps == 3 ? 0 : 1;
}
