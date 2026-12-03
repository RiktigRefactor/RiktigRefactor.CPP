int f() {
    int target = 1;
    int &name = target;
    /*|*/name = 5;
    return target;
}

int main() {
    return f() == 5 ? 0 : 1;
}
