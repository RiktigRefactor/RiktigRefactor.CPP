int f() {
    int x = 1;
    auto copy = [x] { return 3; };
    /*|*/x = 5;
    return copy();
}

int main() {
    return f() == 3 ? 0 : 1;
}
