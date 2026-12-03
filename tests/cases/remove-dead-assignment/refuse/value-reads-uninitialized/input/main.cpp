int f() {
    int source;
    int x = 0;
    source = 4;
    /*|*/x = source;
    return 1;
}

int main() {
    return f() == 1 ? 0 : 1;
}
