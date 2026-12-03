int f() {
    int x = 1;
    /*|*/x = 5; // remember to reset
    return 2;
}

int main() {
    return f() == 2 ? 0 : 1;
}
