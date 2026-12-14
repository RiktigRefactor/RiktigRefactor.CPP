int main() {
    int a = 1;
    int &q = ++a;
    int /*|*/copy = a;
    q = 5;
    return copy == 2 ? 0 : 1;
}
