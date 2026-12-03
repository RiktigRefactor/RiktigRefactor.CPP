int next() {
    static int /*|*/start = 3;
    return start + 1;
}

int main() {
    return next() == 4 ? 0 : 1;
}
