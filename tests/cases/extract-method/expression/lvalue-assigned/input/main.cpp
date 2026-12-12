int main() {
    int values[3] = {1, 2, 3};
    int index = 1;
    /*[*/values[index]/*]*/ = 20;
    return values[1] == 20 ? 0 : 1;
}
