namespace geometry {
int /*keep:|*/side(int n) {
    return n * 4;
}

int /*|*/edgeSum(int m) {
    return m * 4;
}

int twice(int n) {
    return edgeSum(n) + side(n);
}
}

int main() {
    return geometry::twice(1) == 8 ? 0 : 1;
}
