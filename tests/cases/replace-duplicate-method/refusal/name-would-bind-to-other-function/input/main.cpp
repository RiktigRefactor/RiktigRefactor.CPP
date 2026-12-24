int /*keep:|*/pick(int x) {
    return x;
}

int /*|*/pickCopy(int x) {
    return x;
}

struct Chooser {
    int pick(int x) { return -x; }
    int run() { return pickCopy(2); }
};

int main() {
    Chooser c;
    return c.run() == 2 && pick(2) == 2 ? 0 : 1;
}
