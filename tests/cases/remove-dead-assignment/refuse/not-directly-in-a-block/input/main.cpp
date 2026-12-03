int f(bool flag) {
    int x = 1;
    int result = 0;
    if (flag)
        /*|*/x = 5;
    result = 7;
    return result;
}

int main() {
    return f(false) == 7 ? 0 : 1;
}
