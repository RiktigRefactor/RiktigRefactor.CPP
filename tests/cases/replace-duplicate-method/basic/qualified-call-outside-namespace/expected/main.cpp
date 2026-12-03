namespace geometry {
int side(int n) {
    return n * 4;
}

}

int main() {
    return geometry::side(1) == 4 && geometry::side(2) == 8 ? 0 : 1;
}
