static int extracted(int value) {
    return value + 1;
}

int next(int value) {
    return extracted(value);
}

int main() { return next(4) == 5 ? 0 : 1; }
