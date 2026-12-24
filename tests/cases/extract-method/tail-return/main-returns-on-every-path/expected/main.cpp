static int extracted(int value) {
    if (value == 3) {
        return 0;
    }
    return 1;
}

int main() {
    int value = 3;
    return extracted(value);
}
