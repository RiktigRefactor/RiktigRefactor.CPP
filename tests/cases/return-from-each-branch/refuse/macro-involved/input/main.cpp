#define ASSIGN_ONE result = 1

int f(bool a) {
    int result = 0;
    if (a) {
        ASSIGN_ONE;
    } else {
        result = 2;
    }
    return /*|*/result;
}

int main() {
    return f(true) == 1 && f(false) == 2 ? 0 : 1;
}
