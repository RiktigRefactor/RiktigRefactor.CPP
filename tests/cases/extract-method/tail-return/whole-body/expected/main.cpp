static int extracted(int value) {
    if (value < 0) {
        return -1;
    } else {
        return 1;
    }
}

int sign(int value) {
    return extracted(value);
}

int main() { return sign(-3) == -1 && sign(3) == 1 ? 0 : 1; }
