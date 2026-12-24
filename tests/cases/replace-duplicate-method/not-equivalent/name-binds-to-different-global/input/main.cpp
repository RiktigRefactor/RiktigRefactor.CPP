int base = 10;
int offset = 20;

int /*keep:|*/shifted(int x) {
    return x + base;
}

int /*|*/moved(int x) {
    return x + offset;
}

int main() {
    return moved(1) == 21 && shifted(1) == 11 ? 0 : 1;
}
