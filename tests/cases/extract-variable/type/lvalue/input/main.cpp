int main() {
    int values[2] = {1, 2};
    /*[*/values[0]/*]*/ = 5;
    return values[0] == 5 ? 0 : 1;
}
