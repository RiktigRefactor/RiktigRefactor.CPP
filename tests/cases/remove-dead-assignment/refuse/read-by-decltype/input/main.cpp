int f() {
    int x = 1;
    /*|*/x = 5;
    decltype(x) other = 2;
    return other;
}

int main() {
    return f() == 2 ? 0 : 1;
}
