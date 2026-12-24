int f(bool a) {
    int result = 0;
    if (a) {
        return 1;
    } else {
        return 2;
    }
}

int main() {
    return f(true) == 1 && f(false) == 2 ? 0 : 1;
}
