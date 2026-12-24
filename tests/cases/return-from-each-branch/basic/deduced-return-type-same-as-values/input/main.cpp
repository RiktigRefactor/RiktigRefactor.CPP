auto sign(int value) {
    int result = 0;
    if (value < 0) {
        /*|*/result = -1;
    } else {
        result = 1;
    }
    return result;
}

int main() { return sign(-3) == -1 && sign(3) == 1 && sizeof(sign(3)) == sizeof(int) ? 0 : 1; }
