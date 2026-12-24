int f(bool a) {
    int result = 0;
    if (a) {
        result = 1;
    } else {
        result = 2;
    }
    return /*|*/result; // the final answer
}

int main() {
    return f(true) == 1 && f(false) == 2 ? 0 : 1;
}
