int negate(int x) {
    return -x;
}

int main() {
    return negate(3) == negate(3) && negate(-2) == 2 ? 0 : 1;
}
