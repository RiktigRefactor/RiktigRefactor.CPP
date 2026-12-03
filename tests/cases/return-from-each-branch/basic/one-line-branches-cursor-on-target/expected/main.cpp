int sign(int n) {
    int result;
    if (n < 0)
        return -1;
    else if (n == 0)
        return 0;
    else
        return 1;
}

int main() {
    return sign(-5) == -1 && sign(0) == 0 && sign(7) == 1 ? 0 : 1;
}
