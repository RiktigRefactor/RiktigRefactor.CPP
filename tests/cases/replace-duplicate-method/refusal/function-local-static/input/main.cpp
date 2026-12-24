int /*keep:|*/nextA() {
    static int counter = 0;
    return ++counter;
}

int /*|*/nextB() {
    static int counter = 0;
    return ++counter;
}

int main() {
    int a = nextA();
    int b = nextB();
    int c = nextB();
    return a == 1 && b == 1 && c == 2 ? 0 : 1;
}
