struct Box {
    int value;
};

Box f(bool a) {
    Box result{0};
    if (a) {
        result = Box{1};
    } else {
        result = Box{2};
    }
    return /*|*/result;
}

int main() {
    return f(true).value == 1 && f(false).value == 2 ? 0 : 1;
}
