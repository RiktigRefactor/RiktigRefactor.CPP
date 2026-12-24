static int /*keep:|*/square(int x) {
    return x * x;
}

static int /*|*/power2(int y) {
    return y * y;
}

int main() {
    return power2(3) == 9 && square(4) == 16 ? 0 : 1;
}
