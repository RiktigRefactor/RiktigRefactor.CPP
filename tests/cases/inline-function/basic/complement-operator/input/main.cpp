int invert(int bits) { return ~bits; }

int main() {
    int flags = 5;
    int inverted = /*|*/invert(flags);
    return inverted == -6 ? 0 : 1;
}
