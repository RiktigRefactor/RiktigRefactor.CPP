int twice(int x) {
    return x * 2; // Never overflows,
                  // since x is small.
}

int main() {
    return twice(2) - 4;
}
