static int square(int x) {
    return x * x;
}

int main() {
    return square(3) == 9 && square(4) == 16 ? 0 : 1;
}
