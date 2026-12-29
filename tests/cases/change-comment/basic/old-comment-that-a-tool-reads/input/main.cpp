int add(int a, int b) {
    return a + b; /*[*/// why // NOLINT/*]*/
}

int main() { return add(1, 2) - 3; }
