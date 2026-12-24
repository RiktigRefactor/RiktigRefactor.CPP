static int &&extracted(bool useFirst, int &first, int &second) {
    if (useFirst) {
        return static_cast<int &&>(first);
    }
    return static_cast<int &&>(second);
}

int &&pass(int &&first, int &second, bool useFirst) {
    return extracted(useFirst, first, second);
}

int main() {
    int a = 1;
    int b = 2;
    int &&chosen = pass(static_cast<int &&>(a), b, true);
    chosen = 5;
    int &&other = pass(static_cast<int &&>(a), b, false);
    other = 6;
    return a == 5 && b == 6 ? 0 : 1;
}
