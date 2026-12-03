int shared = 3;

int f() {
    int x = 0;
    /*|*/x = shared;
    return 2;
}

int main() {
    return f() == 2 ? 0 : 1;
}
