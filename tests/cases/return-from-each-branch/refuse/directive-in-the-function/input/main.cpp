int sign(int value) {
    int result = 0;
    if (value < 0) {
        result = -1;
#ifdef DOUBLE
        result = result * 2;
#endif
    } else {
        result = 1;
    }
    return /*|*/result;
}

int main() { return sign(-3) == -1 && sign(3) == 1 ? 0 : 1; }
