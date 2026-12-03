int f() {
    int x = 1;
    int *alias = &x;
    /*|*/x = 5;
    return *alias;
}

int main() {
    return f() == 5 ? 0 : 1;
}
