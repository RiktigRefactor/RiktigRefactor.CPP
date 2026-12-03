int f() {
    int x = 1;
    /*|*/x = 5;
    x += 2;
    return x;
}

int main() {
    return f() == 7 ? 0 : 1;
}
