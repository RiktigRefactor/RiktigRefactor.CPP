template <typename T>
T f(T value) {
    T x = value;
    /*|*/x = value;
    return value;
}

int main() {
    return f(2) == 2 ? 0 : 1;
}
