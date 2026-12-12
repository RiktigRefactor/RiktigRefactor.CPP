int bump(int *pointer) { return ++*pointer; }

int main() {
    int value = 1;
    int *pointer = &value;
    int sum = /*[*/bump(pointer) + value/*]*/;
    return (sum == 4 || sum == 3) && value == 2 ? 0 : 1;
}
