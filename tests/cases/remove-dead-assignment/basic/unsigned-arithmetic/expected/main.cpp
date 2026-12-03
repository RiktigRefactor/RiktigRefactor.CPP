unsigned f(unsigned a, unsigned b) {
    unsigned scratch = 0;
    return a - b;
}

int main() {
    return f(3u, 5u) == 4294967294u ? 0 : 1;
}
