int main() {
    int values[3] = {1, 2, 3};
    int index = 1;
    return values[/* next */ /*[*/index + 1/*]*/] == 3 ? 0 : 1;
}
