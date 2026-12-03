int f() {
    static int memory = 0;
    /*|*/memory = 5;
    return 1;
}

int main() {
    return f() == 1 ? 0 : 1;
}
