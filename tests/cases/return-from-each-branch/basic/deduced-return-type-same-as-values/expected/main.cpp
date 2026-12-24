auto sign(int value) {
    int result = 0;
    if (value < 0) {
        return -1;
    } else {
        return 1;
    }
}

int main() { return sign(-3) == -1 && sign(3) == 1 && sizeof(sign(3)) == sizeof(int) ? 0 : 1; }
