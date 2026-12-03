int f() {
    int x = 1;
    /*|*/x = 5;
    ++x;
    return 0;
}

int main() {
    return f() == 0 ? 0 : 1;
}
