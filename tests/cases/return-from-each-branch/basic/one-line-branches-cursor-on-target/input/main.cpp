int sign(int n) {
    int result;
    if (n < 0)
        /*|*/result = -1;
    else if (n == 0)
        result = 0;
    else
        result = 1;
    return result;
}

int main() {
    return sign(-5) == -1 && sign(0) == 0 && sign(7) == 1 ? 0 : 1;
}
