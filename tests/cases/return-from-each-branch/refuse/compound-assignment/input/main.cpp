int f(bool a) {
    int result = 1;
    if (a) {
        result = 5;
    } else {
        result += 2;
    }
    return /*|*/result;
}

int main() {
    return f(true) == 5 && f(false) == 3 ? 0 : 1;
}
