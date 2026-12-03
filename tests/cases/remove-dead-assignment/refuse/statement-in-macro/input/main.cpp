#define RUN(statement) statement

int f() {
    int x = 1;
    RUN(/*|*/x = 5);
    return 2;
}

int main() {
    return f() == 2 ? 0 : 1;
}
