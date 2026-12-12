int bump(int *pointer) { return ++*pointer; }

static int bumpAndRead(int *pointer, int &value) {
    return bump(pointer) + value;
}

int main() {
    int value = 1;
    int *pointer = &value;
    int sum = bumpAndRead(pointer, value);
    return (sum == 4 || sum == 3) && value == 2 ? 0 : 1;
}
