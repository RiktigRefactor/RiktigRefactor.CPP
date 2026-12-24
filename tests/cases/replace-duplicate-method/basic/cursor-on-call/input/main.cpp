int /*keep:|*/negate(int x) {
    return -x;
}

int flip(int y) {
    return -y;
}

int main() {
    return /*|*/flip(3) == negate(3) && flip(-2) == 2 ? 0 : 1;
}
