static decltype(auto) current(int &value) {
    return (value);
}

int main() {
    int value = 41;
    int next = current(value) + 1;
    return next == 42 ? 0 : 1;
}
