unsigned f(unsigned a, unsigned b) {
    unsigned scratch = 0;
    /*|*/scratch = a * b + 7u;
    return a - b;
}

int main() {
    return f(3u, 5u) == 4294967294u ? 0 : 1;
}
