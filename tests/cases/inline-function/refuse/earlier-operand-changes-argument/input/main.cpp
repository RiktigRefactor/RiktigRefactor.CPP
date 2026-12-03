int x = 1;

int g() {
    x = 10;
    return 0;
}

int f(int n) {
    return n * 2;
}

int main() {
    x = 1;
    int r = g() + /*|*/f(x);
    return r == 20 ? 0 : 1;
}
