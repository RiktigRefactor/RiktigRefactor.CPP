namespace geometry {
int /*keep:|*/side(int n) {
    return n * 4;
}

int /*|*/edgeSum(int m) {
    return m * 4;
}
}

int main() {
    return geometry::edgeSum(1) == 4 && geometry::side(2) == 8 ? 0 : 1;
}
