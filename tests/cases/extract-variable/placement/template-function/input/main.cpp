template <typename T>
T twice(T value) {
    return /*[*/value + value/*]*/;
}

int main() {
    return twice(2) == 4 ? 0 : 1;
}
