int main() {
    int cell = 3;
    int *pointer = &cell;
    int /*|*/before = *pointer;
    *pointer = 5;
    return before == 3 && cell == 5 ? 0 : 1;
}
