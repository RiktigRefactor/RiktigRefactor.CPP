int twice(int x) {
    return x * 2; // Never overflows here.
}

int main() {
    return twice(2) - 4;
}
