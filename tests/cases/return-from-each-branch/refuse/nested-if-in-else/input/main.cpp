int f(bool a, bool b) {
    int result = 0;
    if (a) {
        result = 1;
    } else {
        if (b) {
            result = 2;
        } else {
            result = 3;
        }
    }
    return /*|*/result;
}

int main() {
    return f(true, false) == 1 && f(false, true) == 2 && f(false, false) == 3 ? 0 : 1;
}
