#define CURRENT x

int f() {
    int x = 1;
    /*|*/x = 5;
    return CURRENT;
}

int main() {
    return f() == 5 ? 0 : 1;
}
