int g = 0;

int f(bool a) {
    int result = 1;
    if (a) {
        result = 5;
        g = 1;
    } else {
        result = 6;
    }
    return /*|*/result;
}

int main() {
    return f(true) == 5 && f(false) == 6 ? 0 : 1;
}
