int f() {
    volatile int device = 0;
    /*|*/device = 5;
    return 1;
}

int main() {
    return f() == 1 ? 0 : 1;
}
