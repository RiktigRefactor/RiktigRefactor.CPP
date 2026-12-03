enum Color { Red, Green };

int f(int n) {
    unsigned long width = 0;
    Color color = Red;
    /*|*/width = sizeof(n++);
    color = Green;
    return n;
}

int main() {
    return f(3) == 3 ? 0 : 1;
}
