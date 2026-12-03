template <typename T>
T f(bool a) {
    T result = 0;
    if (a) {
        result = 1;
    } else {
        result = 2;
    }
    return /*|*/result;
}

int main() {
    return f<int>(true) == 1 && f<int>(false) == 2 ? 0 : 1;
}
