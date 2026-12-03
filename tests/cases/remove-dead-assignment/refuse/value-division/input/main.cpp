int f(int a, int b) {
    int x = 0;
    /*|*/x = a / b;
    return a;
}

int main() {
    return f(6, 3) == 6 ? 0 : 1;
}
