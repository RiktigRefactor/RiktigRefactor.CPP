int f() {
    int x = 1;
    /*|*/x = 5;
#ifdef READ_IT
    return x;
#endif
    return 2;
}

int main() {
    return f() == 2 ? 0 : 1;
}
