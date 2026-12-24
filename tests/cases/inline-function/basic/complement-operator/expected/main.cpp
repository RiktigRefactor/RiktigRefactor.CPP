int invert(int bits) { return ~bits; }

int main() {
    int flags = 5;
    int bits = flags;
    int inverted = ~bits;
    return inverted == -6 ? 0 : 1;
}
