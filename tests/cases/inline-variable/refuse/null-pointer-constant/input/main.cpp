int pick(long) {
    return 1;
}

int pick(char *) {
    return 2;
}

int main() {
    int /*|*/zero = 0;
    return pick(zero) == 1 ? 0 : 1;
}
