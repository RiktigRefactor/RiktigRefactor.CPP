int f() {
    double ratio = 0;
    bool flag = false;
    ratio = 1.5;
    /*|*/flag = true;
    return 3;
}

int main() {
    return f() == 3 ? 0 : 1;
}
