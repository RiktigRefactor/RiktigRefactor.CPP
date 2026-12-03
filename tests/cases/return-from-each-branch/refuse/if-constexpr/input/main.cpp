int f() {
    int result = 0;
    if constexpr (sizeof(int) >= 2) {
        result = 1;
    } else {
        result = 2;
    }
    return /*|*/result;
}

int main() {
    return f() == 1 ? 0 : 1;
}
