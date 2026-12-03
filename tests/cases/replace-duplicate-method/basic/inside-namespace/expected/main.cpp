namespace geometry {
int side(int n) {
    return n * 4;
}

int twice(int n) {
    return side(n) + side(n);
}
}

int main() {
    return geometry::twice(1) == 8 ? 0 : 1;
}
