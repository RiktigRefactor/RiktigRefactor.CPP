int f(int a, int b) {
    int x = 0;
    /*|*/x = a * b;
    return a;
}

int main() {
    return f(2, 3) == 2 ? 0 : 1;
}
