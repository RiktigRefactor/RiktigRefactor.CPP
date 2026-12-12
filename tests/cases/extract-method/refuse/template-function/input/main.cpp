template <class T> T twice(T value) {
    T result = /*[*/value + value/*]*/;
    return result;
}

int main() { return twice(21) == 42 ? 0 : 1; }
