int main() {
    int values[3] = {1, 2, 3};
    int index = 1;
    return values[([](int index) { return index + 1; }(index))] == 3 ? 0 : 1;
}
